/* Asks for a place at a fixed distance from the thread pointer, which only a program can have. */
__thread int fixed __attribute__((tls_model("initial-exec")));
int get(void) { return fixed; }
