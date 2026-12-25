/* Depends on linked_b.c: on a function and on a thread-local variable of it. */
extern int b_value(void);
extern __thread int b_thread;
int through(void) { return b_thread + 100 * (b_value() == 31); }
