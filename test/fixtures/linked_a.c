extern int program_value(void);
extern int b_value(void);
extern int b_note(int);
__thread int a_thread = 21;
__attribute__((constructor)) static void ready(int argc, char **argv) { b_note(argc == 3 && argv[0] ? 1 : 9); }
int a_value(int n) { return program_value() + a_thread + b_value() + n; }
