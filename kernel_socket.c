
#include "tinyos.h"
#include "kernel_socket.h"


/* port -> listener socket. Global, άρα αρχικά όλα NULL. */
socket_cb* PORT_MAP[MAX_PORT + 1];


/*
	Τα sockets χρησιμοποιούν τα pipes. Ένα συνδεδεμένο socket (PEER) έχει δύο:
	read_pipe (από εκεί διαβάζει) και write_pipe (εκεί γράφει). Ό,τι γράφει το ένα
	socket στο write_pipe του, το διαβάζει το άλλο από το read_pipe του.
	Όλα τα syscalls τρέχουν υπό kernel_mutex, άρα δεν χρειάζονται δικά μας locks.
*/

static file_ops socket_ops;   /* ορίζεται παρακάτω, το χρειάζεται το get_socket */


/* Από fid σε socket_cb, ή NULL αν το fid δεν είναι legal ή δεν είναι socket. */
static socket_cb* get_socket(Fid_t fid)
{
	FCB* fcb = get_fcb(fid);
	if(fcb == NULL || fcb->streamfunc != &socket_ops)
		return NULL;
	return fcb->streamobj;
}


/* Τελειώνει η αναμονή ενός Accept/Connect πάνω στο socket s. Αν στο μεταξύ το
   socket έκλεισε (fcb == NULL) και δεν περιμένει άλλος, το ελευθερώνουμε εδώ. */
static void socket_release(socket_cb* s)
{
	s->refcount--;
	if(s->refcount == 0 && s->fcb == NULL)
		free(s);
}


static int socket_read(void* sockcb, char* buf, unsigned int n)
{
	socket_cb* s = sockcb;
	/* Μόνο τα συνδεδεμένα sockets έχουν pipes. Το read_pipe είναι NULL μετά από ShutDown. */
	if(s->type != SOCKET_PEER || s->peer_s.read_pipe == NULL)
		return -1;
	return pipe_read(s->peer_s.read_pipe, buf, n);
}


static int socket_write(void* sockcb, const char* buf, unsigned int n)
{
	socket_cb* s = sockcb;
	if(s->type != SOCKET_PEER || s->peer_s.write_pipe == NULL)
		return -1;
	return pipe_write(s->peer_s.write_pipe, buf, n);
}


static int socket_close(void* sockcb)
{
	socket_cb* s = sockcb;

	if(s->type == SOCKET_LISTENER) {
		/* Ο listener φεύγει από το PORT_MAP και ξυπνάμε όσους περιμένουν πάνω του:
		   τα Accept (θα επιστρέψουν NOFILE) και τα Connect των αιτημάτων που
		   δεν εξυπηρετήθηκαν (θα επιστρέψουν -1). */
		PORT_MAP[s->port] = NULL;
		kernel_broadcast(& s->listener_s.req_available);
		rlnode* list = & s->listener_s.queue;
		for(rlnode* n = list->next; n != list; n = n->next) {
			connection_request* req = n->obj;
			kernel_broadcast(& req->connected_cv);
		}
	}
	else if(s->type == SOCKET_PEER) {
		/* Κλείνουμε τα δικά μας άκρα των pipes (αν δεν έχουν ήδη κλείσει με ShutDown) */
		if(s->peer_s.write_pipe != NULL)
			pipe_writer_close(s->peer_s.write_pipe);
		if(s->peer_s.read_pipe != NULL)
			pipe_reader_close(s->peer_s.read_pipe);
	}

	/* Σημειώνουμε ότι το socket έκλεισε. Αν περιμένει ακόμα κάποιο Accept/Connect,
	   το free θα γίνει από το socket_release του τελευταίου. */
	s->fcb = NULL;
	if(s->refcount == 0)
		free(s);
	return 0;
}


static file_ops socket_ops = {
	.Open = NULL,
	.Read = socket_read,
	.Write = socket_write,
	.Close = socket_close
};


Fid_t sys_Socket(port_t port)
{
	/* Επιτρεπτά ports: NOPORT (0, δεν δένεται σε port) έως MAX_PORT */
	if(port < 0 || port > MAX_PORT)
		return NOFILE;

	/* Ένα fid και ένα FCB. Αποτυγχάνει αν τα fid έχουν εξαντληθεί. */
	Fid_t fid;
	FCB* fcb;
	if(! FCB_reserve(1, &fid, &fcb))
		return NOFILE;

	/* Φτιάχνουμε το socket. Ξεκινά πάντα ως UNBOUND, όποιο port κι αν έχει.
	   Θα γίνει listener με το Listen ή peer με το Connect/Accept. */
	socket_cb* sock = xmalloc(sizeof(socket_cb));
	sock->refcount = 0;
	sock->fcb = fcb;
	sock->type = SOCKET_UNBOUND;
	sock->port = port;
	sock->connecting = 0;
	rlnode_init(& sock->unbound_s.unbound_socket, sock);

	/* Συνδέουμε το FCB με το socket και με τις λειτουργίες του */
	fcb->streamobj = sock;
	fcb->streamfunc = &socket_ops;
	return fid;
}

int sys_Listen(Fid_t sock)
{
	socket_cb* s = get_socket(sock);

	/* Μη legal fid, ή το socket έχει ήδη αρχικοποιηθεί (δεν είναι UNBOUND) */
	if(s == NULL || s->type != SOCKET_UNBOUND || s->connecting)
		return -1;

	/* Πρέπει να έχει port, και το port να μην έχει ήδη listener */
	if(s->port == NOPORT || PORT_MAP[s->port] != NULL)
		return -1;

	/* Γίνεται listener: ουρά για τα αιτήματα και μπαίνει στο PORT_MAP */
	s->type = SOCKET_LISTENER;
	rlnode_init(& s->listener_s.queue, NULL);
	s->listener_s.req_available = COND_INIT;
	PORT_MAP[s->port] = s;
	return 0;
}


Fid_t sys_Accept(Fid_t lsock)
{
	socket_cb* listener = get_socket(lsock);

	/* Πρέπει να είναι legal fid και listener */
	if(listener == NULL || listener->type != SOCKET_LISTENER)
		return NOFILE;

	/* Περιμένουμε αίτημα. Το refcount εμποδίζει το free του listener αν κάποιος
	   τον κλείσει όσο κοιμόμαστε. */
	listener->refcount++;
	while(is_rlist_empty(& listener->listener_s.queue) && PORT_MAP[listener->port] == listener)
		kernel_wait(& listener->listener_s.req_available, SCHED_USER);

	/* Αν ο listener έκλεισε όσο περιμέναμε, αποτυχία */
	if(PORT_MAP[listener->port] != listener) {
		socket_release(listener);
		return NOFILE;
	}

	/* Δεσμεύουμε fid και FCB για το νέο socket του server. Το κάνουμε ΠΡΙΝ βγάλουμε
	   το αίτημα από την ουρά, ώστε αν αποτύχει το αίτημα να μένει στην ουρά. */
	Fid_t fid;
	FCB* fcb;
	if(! FCB_reserve(1, &fid, &fcb)) {
		socket_release(listener);
		return NOFILE;
	}

	/* Παίρνουμε το πρώτο αίτημα (FIFO) και το socket του πελάτη που το έκανε */
	rlnode* node = rlist_pop_front(& listener->listener_s.queue);
	connection_request* req = node->obj;
	socket_cb* client = req->peer;

	/* Φτιάχνουμε το socket του server (peer) και το συνδέουμε με το FCB του */
	socket_cb* server = xmalloc(sizeof(socket_cb));
	server->refcount = 0;
	server->fcb = fcb;
	server->type = SOCKET_PEER;
	server->port = listener->port;
	fcb->streamobj = server;
	fcb->streamfunc = &socket_ops;

	/* Δύο pipes, ένα για κάθε κατεύθυνση. create_pipe(reader, writer). */
	pipe_cb* client_to_server = create_pipe(server->fcb, client->fcb);
	pipe_cb* server_to_client = create_pipe(client->fcb, server->fcb);

	server->peer_s.read_pipe = client_to_server;
	server->peer_s.write_pipe = server_to_client;
	client->type = SOCKET_PEER;
	client->peer_s.read_pipe = server_to_client;
	client->peer_s.write_pipe = client_to_server;

	/* Ειδοποιούμε το Connect ότι το αίτημα έγινε δεκτό. Μετά από αυτό δεν
	   ξαναπειράζουμε το req: ζει στη στοίβα του Connect, που θα τερματίσει. */
	req->admitted = 1;
	kernel_signal(& req->connected_cv);

	socket_release(listener);
	return fid;
}


int sys_Connect(Fid_t sock, port_t port, timeout_t timeout)
{
	socket_cb* client = get_socket(sock);

	/* Μόνο UNBOUND socket μπορεί να συνδεθεί (όχι listener ή ήδη συνδεδεμένο) */
	if(client == NULL || client->type != SOCKET_UNBOUND || client->connecting)
		return -1;

	/* Το port πρέπει να είναι legal (όχι NOPORT) και να έχει listener */
	if(port <= NOPORT || port > MAX_PORT)
		return -1;
	socket_cb* listener = PORT_MAP[port];
	if(listener == NULL)
		return -1;

	/* Κρατάμε και τα δύο sockets ζωντανά όσο περιμένουμε:
	   - τον listener με το refcount (ο listener μπορεί να κλείσει, και πρέπει να
	     μείνει η ουρά του ως το τέλος),
	   - το δικό μας socket με FCB_incref (αν κάποιος κάνει Close το fid μας όσο
	     περιμένουμε, το πραγματικό κλείσιμο θα γίνει στο FCB_decref στο τέλος). */
	listener->refcount++;
	FCB_incref(client->fcb);
	client->connecting = 1;     /* δεύτερο Connect/Listen στο ίδιο socket απορρίπτεται */

	/* Το αίτημα ζει στη στοίβα μας, γι' αυτό πρέπει να το βγάλουμε από την ουρά
	   του listener πριν επιστρέψουμε, αν δεν το εξυπηρέτησε ο Accept. */
	connection_request req;
	req.admitted = 0;
	req.peer = client;
	req.connected_cv = COND_INIT;
	rlnode_init(& req.queue_node, &req);

	rlist_push_back(& listener->listener_s.queue, & req.queue_node);
	kernel_signal(& listener->listener_s.req_available);

	/* Αρνητικό timeout σημαίνει άπειρη αναμονή. Αλλιώς ms -> µs για το kernel_timedwait. */
	TimerDuration wait;
	if((long) timeout < 0 || timeout > NO_TIMEOUT / 1000)
		wait = NO_TIMEOUT;          /* άπειρη, ή τόσο μεγάλη που το *1000 θα ξεχείλιζε */
	else
		wait = timeout * 1000ul;

	/* Περιμένουμε ώσπου να γίνει δεκτό το αίτημα, να κλείσει ο listener ή να λήξει ο χρόνος.
	   Τη connected_cv τη ξυπνούν μόνο το Accept και το Close του listener, και τα δύο
	   τερματίζουν το loop, άρα το timeout δεν μπορεί να ξαναρχίσει από την αρχή. */
	while(! req.admitted && PORT_MAP[port] == listener) {
		if(! kernel_timedwait(& req.connected_cv, SCHED_USER, wait))
			break;           /* timeout */
	}

	int admitted = req.admitted;
	if(! admitted)
		client->connecting = 0;   /* αν έγινε δεκτό, το socket είναι πλέον PEER */
	if(! admitted)
		rlist_remove(& req.queue_node);

	socket_release(listener);
	FCB_decref(client->fcb);    /* αντιστρέφει το FCB_incref */
	return admitted ? 0 : -1;
}


int sys_ShutDown(Fid_t sock, shutdown_mode how)
{
	socket_cb* s = get_socket(sock);

	/* Μόνο συνδεδεμένο socket έχει pipes να κλείσουμε */
	if(s == NULL || s->type != SOCKET_PEER)
		return -1;

	if(how != SHUTDOWN_READ && how != SHUTDOWN_WRITE && how != SHUTDOWN_BOTH)
		return -1;

	/* Κλείνουμε το άκρο που ζητήθηκε και βάζουμε NULL, ώστε (α) το Read/Write
	   να επιστρέφουν -1 και (β) να μην ξανακλειστεί το ίδιο άκρο, π.χ. από
	   δεύτερο ShutDown ή από το Close (αλλιώς double free). */
	if((how == SHUTDOWN_READ || how == SHUTDOWN_BOTH) && s->peer_s.read_pipe != NULL) {
		pipe_reader_close(s->peer_s.read_pipe);
		s->peer_s.read_pipe = NULL;
	}
	if((how == SHUTDOWN_WRITE || how == SHUTDOWN_BOTH) && s->peer_s.write_pipe != NULL) {
		pipe_writer_close(s->peer_s.write_pipe);
		s->peer_s.write_pipe = NULL;
	}
	return 0;
}
