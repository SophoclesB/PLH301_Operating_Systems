
#include "tinyos.h"
#include "kernel_socket.h"


/* port -> listener socket. Global, άρα αρχικά όλα NULL. */
socket_cb* PORT_MAP[MAX_PORT + 1];


Fid_t sys_Socket(port_t port)
{
	return NOFILE;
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

