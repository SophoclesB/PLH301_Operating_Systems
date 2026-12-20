#ifndef __KERNEL_SOCKET_H
#define __KERNEL_SOCKET_H

#include "tinyos.h"
#include "kernel_streams.h"   /* FCB */
#include "kernel_cc.h"        /* CondVar */
#include "kernel_pipe.h"      /* pipe_cb: ένα συνδεδεμένο socket είναι δύο pipes */

/*
	Sockets (τοπικά), με τη δομή του 9ου φροντιστηρίου.

	Ένα socket ξεκινά UNBOUND (από το Socket). Με το Listen γίνεται LISTENER
	και μπαίνει στο PORT_MAP. Με Connect/Accept δημιουργούνται δύο PEER sockets,
	συνδεδεμένα με δύο pipes (ένα για κάθε κατεύθυνση).
*/

typedef enum {
	SOCKET_LISTENER,
	SOCKET_UNBOUND,
	SOCKET_PEER
} socket_type;

typedef struct socket_control_block socket_cb;

/* Πεδία μόνο για listener: η ουρά με τα αιτήματα σύνδεσης. */
typedef struct listener_socket {
	rlnode queue;           /* ουρά από connection_request */
	CondVar req_available;  /* εδώ περιμένει το Accept για νέο αίτημα */
} listener_socket;

/* Πεδία μόνο για unbound socket. */
typedef struct unbound_socket {
	rlnode unbound_socket;
} unbound_socket;

/* Πεδία μόνο για peer socket: τα δύο pipes της σύνδεσης.
   Δεν κρατάμε δείκτη στο socket της άλλης άκρης: δεν τον χρειαζόμαστε
   (η επικοινωνία γίνεται μέσω των pipes) και θα μπορούσε να δείχνει σε
   socket που έχει ήδη κλείσει. */
typedef struct peer_socket {
	pipe_cb* write_pipe;    /* εδώ γράφει αυτό το socket (NULL αν έγινε ShutDown) */
	pipe_cb* read_pipe;     /* από εδώ διαβάζει αυτό το socket (NULL αν έγινε ShutDown) */
} peer_socket;

/** @brief Socket control block. */
struct socket_control_block {
	uint refcount;          /* πόσα Accept/Connect περιμένουν τώρα πάνω σε αυτό το socket.
	                           Όσο είναι > 0, το Close δεν κάνει free (θα το κάνει το τελευταίο
	                           Accept/Connect που θα ξυπνήσει). */
	FCB* fcb;               /* το FCB του socket, NULL όταν το socket έχει κλείσει */
	socket_type type;       /* ποιο πεδίο του union ισχύει */
	port_t port;            /* NOPORT αν δεν έχει port */
	int connecting;         /* 1 όσο εκκρεμεί ένα Connect πάνω σε αυτό το socket */

	/* Ένα socket είναι κάθε στιγμή ενός μόνο τύπου, άρα αρκεί ένα union. */
	union {
		listener_socket listener_s;
		unbound_socket unbound_s;
		peer_socket peer_s;
	};
};

/* Αίτημα σύνδεσης: το φτιάχνει το Connect, το εξυπηρετεί το Accept. */
typedef struct connection_request {
	int admitted;           /* 1 όταν το Accept δεχτεί το αίτημα */
	socket_cb* peer;        /* το socket που έκανε Connect */
	CondVar connected_cv;   /* εδώ περιμένει το Connect (kernel_timedwait) */
	rlnode queue_node;      /* κόμβος στην ουρά του listener */
} connection_request;

/* port -> listener socket, ή NULL αν δεν υπάρχει listener στο port. */
extern socket_cb* PORT_MAP[MAX_PORT + 1];

#endif
