
#include "tinyos.h"
#include "kernel_socket.h"


/* port -> listener socket. Global, άρα αρχικά όλα NULL. */
socket_cb* PORT_MAP[MAX_PORT + 1];


/*
	Οι λειτουργίες του stream ενός socket (Read, Write, Close).
	Προς το παρόν είναι προσωρινές: το Read/Write θα καλούν τα pipes όταν το
	socket συνδεθεί (ενότητα Read/Write/Close), και το Close θα ξέρει να
	κλείνει και listener ή συνδεδεμένο socket.
*/
static int socket_read(void* sockcb, char* buf, unsigned int n)
{
	return -1;
}

static int socket_write(void* sockcb, const char* buf, unsigned int n)
{
	return -1;
}

static int socket_close(void* sockcb)
{
	free(sockcb);        /* προς το παρόν υπάρχουν μόνο unbound sockets */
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
	rlnode_init(& sock->unbound_s.unbound_socket, sock);

	/* Συνδέουμε το FCB με το socket και με τις λειτουργίες του */
	fcb->streamobj = sock;
	fcb->streamfunc = &socket_ops;
	return fid;
}

int sys_Listen(Fid_t sock)
{
	return -1;
}


Fid_t sys_Accept(Fid_t lsock)
{
	return NOFILE;
}


int sys_Connect(Fid_t sock, port_t port, timeout_t timeout)
{
	return -1;
}


int sys_ShutDown(Fid_t sock, shutdown_mode how)
{
	return -1;
}

