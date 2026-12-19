
#include "tinyos.h"
#include "kernel_pipe.h"


/*
	Ένα pipe είναι ένα κυκλικό buffer (bounded buffer, producer/consumer).
	Όλα τα syscalls τρέχουν υπό kernel_mutex (monitor), άρα δεν χρειάζονται
	δικά μας locks: μόνο αναμονή με kernel_wait όταν το buffer είναι γεμάτο/άδειο.
*/


/* Τα άκρα ενός pipe είναι μονόδρομα: το κάθε άκρο έχει μόνο τη μία λειτουργία,
   και η άλλη επιστρέφει πάντα -1 (δεν μπορούμε να αφήσουμε NULL στο file_ops,
   γιατί το sys_Read/sys_Write θα καλούσε δείκτη NULL και θα κράσαρε). */
static int pipe_no_read(void* pipecb, char* buf, unsigned int n)
{
	return -1;
}

static int pipe_no_write(void* pipecb, const char* buf, unsigned int n)
{
	return -1;
}

/* Πίνακες file_ops: ο ένας για το άκρο ανάγνωσης, ο άλλος για το άκρο εγγραφής. */
static file_ops reader_ops = {
	.Open = NULL,
	.Read = pipe_read,
	.Write = pipe_no_write,
	.Close = pipe_reader_close
};

static file_ops writer_ops = {
	.Open = NULL,
	.Read = pipe_no_read,
	.Write = pipe_write,
	.Close = pipe_writer_close
};


pipe_cb* create_pipe(FCB* reader, FCB* writer)
{
	/* xmalloc: malloc που τερματίζει το πρόγραμμα αν αποτύχει (util.h) */
	pipe_cb* p = xmalloc(sizeof(pipe_cb));

	p->reader = reader;
	p->writer = writer;
	p->has_space = COND_INIT;
	p->has_data = COND_INIT;
	p->w_position = 0;
	p->r_position = 0;
	p->count = 0;          /* το buffer ξεκινά άδειο */
	return p;
}


int sys_Pipe(pipe_t* pipe)
{
	Fid_t fid[2];
	FCB* fcb[2];

	/* Δεσμεύει 2 fid και 2 FCB μαζί. Αποτυγχάνει αν δεν υπάρχουν ελεύθερα. */
	if(! FCB_reserve(2, fid, fcb))
		return -1;

	pipe_cb* p = create_pipe(fcb[0], fcb[1]);

	/* Συνδέουμε κάθε FCB με το pipe και με τις λειτουργίες του άκρου του. */
	fcb[0]->streamobj = p;
	fcb[0]->streamfunc = &reader_ops;
	fcb[1]->streamobj = p;
	fcb[1]->streamfunc = &writer_ops;

	pipe->read = fid[0];
	pipe->write = fid[1];
	return 0;
}


int pipe_write(void* pipecb, const char* buf, unsigned int n)
{
	pipe_cb* p = pipecb;

	/* Έλεγχος πριν και μετά την αναμονή: αν κάποιο άκρο έκλεισε, -1 */
	if(p->writer == NULL || p->reader == NULL)
		return -1;

	/* while και όχι if: μετά το ξύπνημα ο έλεγχος γίνεται ξανά, γιατί
	   κάποιος άλλος writer μπορεί να γέμισε το buffer στο μεταξύ. */
	while(p->count == PIPE_BUFFER_SIZE && p->reader != NULL)
		kernel_wait(&p->has_space, SCHED_PIPE);

	if(p->reader == NULL)
		return -1;

	/* Γράφουμε όσα χωράνε (το πολύ n), με wrap-around στο τέλος του πίνακα. */
	unsigned int written = 0;
	while(written < n && p->count < PIPE_BUFFER_SIZE) {
		p->buffer[p->w_position] = buf[written];
		p->w_position = (p->w_position + 1) % PIPE_BUFFER_SIZE;
		p->count++;
		written++;
	}

	/* Υπάρχουν πλέον δεδομένα: ξύπνα τους readers που περιμένουν */
	kernel_broadcast(&p->has_data);
	return written;
}


int pipe_read(void* pipecb, char* buf, unsigned int n)
{
	pipe_cb* p = pipecb;

	if(p->reader == NULL)
		return -1;

	/* Περιμένουμε όσο είναι άδειο, εκτός αν ο writer έχει κλείσει. */
	while(p->count == 0 && p->writer != NULL)
		kernel_wait(&p->has_data, SCHED_PIPE);

	/* Άδειο και ο writer έκλεισε: τέλος δεδομένων (EOF) */
	if(p->count == 0)
		return 0;

	/* Διαβάζουμε όσα υπάρχουν (το πολύ n), με wrap-around. */
	unsigned int done = 0;
	while(done < n && p->count > 0) {
		buf[done] = p->buffer[p->r_position];
		p->r_position = (p->r_position + 1) % PIPE_BUFFER_SIZE;
		p->count--;
		done++;
	}

	/* Έχει ελευθερωθεί χώρος: ξύπνα τους writers που περιμένουν */
	kernel_broadcast(&p->has_space);
	return done;
}


int pipe_writer_close(void* pipecb)
{
	pipe_cb* p = pipecb;

	p->writer = NULL;
	/* Οι readers που κοιμούνται πρέπει να δουν το EOF */
	kernel_broadcast(&p->has_data);

	/* Free μόνο όταν έχουν κλείσει και τα δύο άκρα (αλλιώς double free) */
	if(p->reader == NULL)
		free(p);
	return 0;
}


int pipe_reader_close(void* pipecb)
{
	pipe_cb* p = pipecb;

	p->reader = NULL;
	/* Οι writers που κοιμούνται πρέπει να δουν ότι δεν υπάρχει reader (-1) */
	kernel_broadcast(&p->has_space);

	if(p->writer == NULL)
		free(p);
	return 0;
}
