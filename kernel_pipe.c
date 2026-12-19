
#include "tinyos.h"
#include "kernel_pipe.h"


int sys_Pipe(pipe_t* pipe)
{
	return -1;
}



/* Skeleton (Ticket 10): stubs ώστε το make να περνά. Η υλοποίηση έρχεται στα pipes. */

pipe_cb* create_pipe(FCB* reader, FCB* writer)
{
	return NULL;
}


int pipe_write(void* pipecb, const char* buf, unsigned int n)
{
	return -1;
}


int pipe_read(void* pipecb, char* buf, unsigned int n)
{
	return -1;
}


int pipe_writer_close(void* pipecb)
{
	return -1;
}


int pipe_reader_close(void* pipecb)
{
	return -1;
}
