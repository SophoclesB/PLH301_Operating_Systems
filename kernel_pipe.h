#ifndef __KERNEL_PIPE_H
#define __KERNEL_PIPE_H

#include "tinyos.h"
#include "kernel_streams.h"   /* FCB */
#include "kernel_cc.h"        /* CondVar, kernel_wait, kernel_broadcast */

/*
	Pipes: κοινό "συμβόλαιο" (interface) για pipes και sockets.

	Ένα pipe είναι ένα κυκλικό buffer σταθερού μεγέθους (bounded buffer,
	το πρόβλημα producer/consumer): ο writer γράφει στο w_position, ο reader
	διαβάζει από το r_position, και οι δύο προχωρούν κυκλικά.

	Τα sockets χρησιμοποιούν τις ίδιες συναρτήσεις: ένα συνδεδεμένο socket
	έχει δύο pipes, ένα για κάθε κατεύθυνση.
*/

/* Το tinyos.h λέει ότι το buffer είναι 4 έως 16 KB: διαλέγουμε 8 KB. */
#define PIPE_BUFFER_SIZE 8192

/** @brief Pipe control block. */
typedef struct pipe_control_block {
	FCB* reader;            /* FCB του άκρου ανάγνωσης, NULL όταν κλείσει */
	FCB* writer;            /* FCB του άκρου εγγραφής, NULL όταν κλείσει */

	CondVar has_space;      /* εδώ περιμένει ο writer όταν το buffer είναι γεμάτο */
	CondVar has_data;       /* εδώ περιμένει ο reader όταν το buffer είναι άδειο */

	int w_position;         /* επόμενη θέση εγγραφής στο buffer */
	int r_position;         /* επόμενη θέση ανάγνωσης από το buffer */
	int count;              /* πόσα bytes υπάρχουν τώρα στο buffer. Χωρίς αυτό,
	                           όταν w_position == r_position δεν ξέρουμε αν το
	                           buffer είναι άδειο ή γεμάτο. */

	int busy;               /* πόσα pipe_read/pipe_write εκτελούνται τώρα πάνω στο pipe
	                           (και κοιμούνται ίσως). Το free γίνεται μόνο όταν είναι 0. */

	char buffer[PIPE_BUFFER_SIZE];
} pipe_cb;


/*
	Δημιουργεί (malloc) και αρχικοποιεί ένα pipe_cb με άδειο buffer.
	reader/writer: τα FCB των δύο άκρων (στα sockets, τα FCB των δύο sockets).
	Το χρησιμοποιούν το sys_Pipe και το sys_Accept.
*/
pipe_cb* create_pipe(FCB* reader, FCB* writer);

/*
	Οι παρακάτω έχουν τις ίδιες υπογραφές με τα Read/Write/Close του
	file_ops (kernel_dev.h), γι' αυτό παίρνουν void* και όχι pipe_cb*:
	έτσι μπαίνουν κατευθείαν στους πίνακες file_ops.
*/

/*
	Γράφει έως n bytes. Μπλοκάρει όσο το buffer είναι γεμάτο και ο reader
	είναι ανοιχτός. Επιστρέφει πόσα bytes έγραψε (>= 1), ή -1 αν έχει κλείσει
	ο reader ή ο writer.
*/
int pipe_write(void* pipecb, const char* buf, unsigned int n);

/*
	Διαβάζει έως n bytes. Μπλοκάρει όσο το buffer είναι άδειο και ο writer
	είναι ανοιχτός. Επιστρέφει πόσα bytes διάβασε (>= 1), 0 αν το buffer είναι
	άδειο και ο writer έκλεισε (τέλος δεδομένων), ή -1 αν έχει κλείσει ο reader.
*/
int pipe_read(void* pipecb, char* buf, unsigned int n);

/*
	Κλείνουν το ένα άκρο: βάζουν reader ή writer = NULL και ξυπνούν όσους
	περιμένουν στο άλλο άκρο. Όταν κλείσουν και τα δύο άκρα, κάνουν free το pipe_cb.
	ΠΡΟΣΟΧΗ: κάθε close καλείται ΜΙΑ φορά ανά άκρο (αλλιώς double free).
	Επιστρέφουν 0.
*/
int pipe_writer_close(void* pipecb);
int pipe_reader_close(void* pipecb);

#endif
