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
| Pipes | ΤΕΛΕΙΩΣΕ. kernel_pipe.c, pipe_tests 6/6 (1,2,4 πυρήνες), shell `ls, cap, lenum` ΟΚ, valgrind καθαρό. |
| Sockets | `kernel_socket.h`, `kernel_socket.c` |
| OpenInfo | ΤΕΛΕΙΩΣΕ. sys_OpenInfo/info_read (kernel_proc.c), 3 tests στα user_tests (basic, εξαντλημένα fid, zombie), shell `sysinfo` ΟΚ, valgrind καθαρό. |

## Tests

- Pipes: `./validate_api -c 1,2 -t 1,2 pipe_tests`, shell: `ls | cap | lenum`
- Sockets: `./validate_api -c 2 -t 2 socket_tests`, shell: `rserver` στο terminal 0, `rcli repeat 10 symposium 10 5` στο 1
- OpenInfo: δεν έχει έτοιμα tests. Shell: `repeat 10 symposium 10 5` στο terminal 0, `sysinfo` στο 1
- Πάντα: `./validate_api -t 2 basic_tests` και `thread_tests`
- Τέλος: `./validate_api -c 1,2,4 -t 0,1,2 pipe_tests socket_tests basic_tests thread_tests`

## Κατάσταση

| Κομμάτι | Κατάσταση |
|---|---|
| Skeleton | Έτοιμο: headers + stubs. make OK, basic_tests 31/31. |
| Pipes | Υλοποιημένα (kernel_pipe.c). pipe_tests 6/6 σε 1,2,4 πυρήνες, thread_tests 14/14, valgrind καθαρό σε 3 tests. Μένει: δοκιμή του pipeline ls, cap, lenum στο shell. |
| Sockets | Δεν ξεκίνησε (Read/Write θέλουν πρώτα τα pipes) |
| OpenInfo | Υλοποιημένο (sys_OpenInfo, info_read στο kernel_proc.c) + test_openinfo_basic στα user_tests, περνά σε 1,2 πυρήνες, valgrind καθαρό. Μένει: sysinfo στο shell, 1-2 ακόμα tests (zombie, fid εξαντλημένα). |

## Αποφάσεις

- 19/12: το `count` στο pipe_cb ξεχωρίζει άδειο από γεμάτο buffer. Buffer 8 KB.
- 19/12: δουλειά χύμα στο κοινό branch `part2` (όχι tickets ανά άτομο).

- 19/12: τα άκρα pipe έχουν πίνακες file_ops reader_ops/writer_ops. Το άκρο που δεν χρησιμοποιείται (π.χ. Write στο reader) επιστρέφει -1, δεν αφήνουμε NULL.
- 19/12: pipe_write/pipe_read μεταφέρουν μερικά bytes (όσα χωράνε/υπάρχουν), όπως επιτρέπει το tinyos.h, byte-byte με % PIPE_BUFFER_SIZE (απλό, όχι memcpy).
- 19/12: ρυθμός δουλειάς: μία μικρή ενότητα τη φορά, με σύντομο «τι και γιατί». Όχι ολόκληρο κομμάτι με ένα prompt.

- 19/12: OpenInfo: stream με cursor πάνω στο PT, ένα procinfo ανά μη-FREE PCB ανά Read, -1 αν το buffer είναι μικρότερο από sizeof(procinfo), 0 στο τέλος.

## Επόμενο βήμα

Μένουν τα sockets (Sofoklis): Socket, Listen, Connect, Accept, Read/Write/Close, ShutDown, και socket_tests.
Μετά, και οι δύο: όλα τα tests μαζί, valgrind, σχόλια, σβήσιμο αυτού του αρχείου, PR στο main.
