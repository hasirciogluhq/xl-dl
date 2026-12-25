__thread int b_thread = 31;
static __thread char padding[70] __attribute__((aligned(64)));
static int order;
int b_note(int n) { return order = order * 10 + n; }
__attribute__((constructor)) static void ready(void) { b_note(2 + padding[69] + (int)((unsigned long)padding & 63)); }
int b_value(void) { return b_thread; }
int b_order(void) { return order; }
