# Part 2: κατάσταση εργασίας (pipes, sockets, OpenInfo)

Κοινό αρχείο για τον Spyros και τον Σοφοκλή. Δουλεύουμε με σειρά «παραλαβή-παράδοση»:
όποιος μπαίνει διαβάζει αυτό το αρχείο, συνεχίζει, και στο τέλος το ενημερώνει.
Πριν από το τελικό merge στο main, το αρχείο σβήνεται.

**Κανόνας:** μετά από ΚΑΘΕ αλλαγή ή απόφαση ενημερώνεται αμέσως αυτό το αρχείο (και push),
ώστε όποιος μπει μετά να είναι up to date. Αποφάσεις σχεδιασμού γράφονται στην ενότητα «Αποφάσεις».

**Χάρτης προόδου (gamified):** https://claude.ai/artifact/Lb9tuNUiivPtQiBfQeVry1 (ιδιωτικός, τον ενημερώνει το Claude του Spyros).

## Ροή κάθε συνεδρίας

Branch: `part2` (κοινό, όλη η δουλειά του Part 2 γίνεται εδώ).

**Παραλαβή** (στην αρχή, πες στο Claude Code «παραλαβή»):
1. `git switch part2` και `git pull`.
2. Διάβασε αυτό το αρχείο και το `git log --oneline -10`.
3. `make` και τα tests της ενότητας «Tests». Πες μου τι περνά, τι όχι, και ποιο είναι το επόμενο βήμα.

**Παράδοση** (στο τέλος, πες «παράδοση»):
1. `make` χωρίς νέα warnings και `./validate_api -t 2 basic_tests` 31/31.
2. Ενημέρωσε τις ενότητες «Κατάσταση» και «Επόμενο βήμα» παρακάτω (σύντομα).
3. Commit (μικρά, με περιγραφικό μήνυμα) και `git push`.

Αν δουλεύουμε την ίδια ώρα: `git pull` πριν από κάθε push, και μήνυμα στον άλλον «μπαίνω / βγαίνω».

## Συμβόλαιο pipes (μην το αλλάξετε χωρίς να το πείτε στον άλλον)

Τα δηλώνει το `kernel_pipe.h`, τα χρησιμοποιούν και τα sockets.
- `create_pipe(reader, writer)`: malloc + άδειο buffer. Το καλούν το `sys_Pipe` και το `sys_Accept`.
- `pipe_write`: >= 1 bytes, ή -1 αν έκλεισε ο reader ή ο writer. Μπλοκάρει όσο είναι γεμάτο.
- `pipe_read`: >= 1 bytes, 0 = τέλος δεδομένων (άδειο και writer κλειστός), -1 αν έκλεισε ο reader.
- `pipe_reader_close` / `pipe_writer_close`: κλείνουν ένα άκρο, ξυπνούν το άλλο,
  free όταν κλείσουν και τα δύο. **Μία φορά ανά άκρο** (στο socket: μετά το close, δείκτης = NULL).

## Αρχεία

| Κομμάτι | Αρχεία |
|---|---|
| Pipes | `kernel_pipe.h`, `kernel_pipe.c` |
| Sockets | `kernel_socket.h`, `kernel_socket.c` |
| OpenInfo | `kernel_proc.c` (`sys_OpenInfo`) |

## Tests

- Pipes: `./validate_api -c 1,2 -t 1,2 pipe_tests`, shell: `ls | cap | lenum`
- Sockets: `./validate_api -c 2 -t 2 socket_tests`, shell: `rserver` στο terminal 0, `rcli repeat 10 symposium 10 5` στο 1
- OpenInfo: δικά μας tests: `./validate_api -c 1,2,4 -t 1 test_openinfo_basic test_openinfo_fails_on_exhausted_fid test_openinfo_shows_zombie`. Shell: `repeat 10 symposium 10 5` στο terminal 0, `sysinfo` στο 1
- Πάντα: `./validate_api -t 2 basic_tests` και `thread_tests`
- Τέλος: `./validate_api -c 1,2,4 -t 0,1,2 pipe_tests socket_tests basic_tests thread_tests`

## Κατάσταση

| Κομμάτι | Κατάσταση |
|---|---|
| Skeleton | Έτοιμο: headers + stubs. make OK, basic_tests 31/31. |
| Pipes | ΤΕΛΕΙΩΣΕ. kernel_pipe.c, pipe_tests 6/6 (1,2,4 πυρήνες), shell `ls, cap, lenum` ΟΚ, valgrind καθαρό. |
| Sockets | ΤΕΛΕΙΩΣΑΝ (commit c7db307). socket_tests 25/25 σε -c 1,2,4, valgrind καθαρό, rserver/rcli OK. |
| OpenInfo | ΤΕΛΕΙΩΣΕ. sys_OpenInfo/info_read (kernel_proc.c), 3 tests στα user_tests (basic, εξαντλημένα fid, zombie), shell `sysinfo` ΟΚ, valgrind καθαρό. |

## Αποφάσεις

- 19/12: το `count` στο pipe_cb ξεχωρίζει άδειο από γεμάτο buffer. Buffer 8 KB.
- 19/12: δουλειά χύμα στο κοινό branch `part2` (όχι tickets ανά άτομο).

- 19/12: τα άκρα pipe έχουν πίνακες file_ops reader_ops/writer_ops. Το άκρο που δεν χρησιμοποιείται (π.χ. Write στο reader) επιστρέφει -1, δεν αφήνουμε NULL.
- 19/12: pipe_write/pipe_read μεταφέρουν μερικά bytes (όσα χωράνε/υπάρχουν), όπως επιτρέπει το tinyos.h, byte-byte με % PIPE_BUFFER_SIZE (απλό, όχι memcpy).
- 19/12: ρυθμός δουλειάς: μία μικρή ενότητα τη φορά, με σύντομο «τι και γιατί». Όχι ολόκληρο κομμάτι με ένα prompt.

- 19/12: OpenInfo: stream με cursor πάνω στο PT, ένα procinfo ανά μη-FREE PCB ανά Read, -1 αν το buffer είναι μικρότερο από sizeof(procinfo), 0 στο τέλος.

- 20/12: ΑΛΛΑΓΗ: τα sockets τα κάνει ο Spyros (ο Sofoklis είναι διακοπές, δεν έχει ανεβάσει τίποτα). Ο Sofoklis θα δει τον κώδικα μετά, για την προφορική. Στόχος: απλός, κατανοητός κώδικας, 10/10.

- 20/12: Sockets: αφαιρέθηκε το πεδίο `peer` από το peer_socket (δεν χρειάζεται, μπορούσε να δείχνει σε κλειστό socket). refcount = πόσα Accept/Connect περιμένουν. fcb == NULL σημαίνει «το socket έκλεισε»: το free το κάνει το Close αν refcount == 0, αλλιώς ο τελευταίος που ξυπνά (socket_release).
- 20/12: Διορθώσεις από code review: (α) pipe_cb απέκτησε πεδίο `busy` (πόσα pipe_read/pipe_write τρέχουν μέσα του): το free γίνεται μόνο όταν έκλεισαν και τα δύο άκρα και busy == 0, και το κλείσιμο ενός άκρου ξυπνά και τους δύο τύπους κοιμισμένων, ώστε ένα ShutDown να μη αφήνει thread να ξυπνήσει σε ελευθερωμένο pipe (αλλαγή στο kernel_pipe.h, να το πούμε στον Sofoklis). (β) πεδίο `connecting` στο socket_cb: δεύτερο Connect ή Listen σε socket με εκκρεμές Connect απορρίπτεται. (γ) το timeout του Connect περιορίζεται ώστε το *1000 να μη ξεχειλίσει.

## Επόμενο βήμα

Τελική ενοποίηση: όλα τα tests μαζί, valgrind, σχόλια, σβήσιμο αυτού του αρχείου, PR στο main.
