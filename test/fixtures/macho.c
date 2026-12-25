/* A macOS library with what a loader must serve: thread-local variables with a relocated initial value, initializers, finalizers,
   symbols of others, a constant table with pointers. Built with clang and lld for Mach-O, and run on Linux too:
   it needs nothing but `host_add` and `host_value`, which the test gives. */
extern int host_add(int, int);
extern int host_value[4];
extern int nowhere(void) __attribute__((weak_import));

static int target = 5;
static _Thread_local int *pointer = &target;
_Thread_local int counter = 7;
static _Thread_local char zeros[300];

int plain = 11;
static int one(void) { return 1; }
static int two(void) { return 2; }
static int (*const table[])(void) = {one, two};
static int *third = &host_value[2]; /* a bind with an addend */

static volatile int order; /* volatile: the compiler must keep both functions */
__attribute__((constructor)) static void first(void) { order = order * 10 + 1; }
__attribute__((constructor)) static void second(void) { order = order * 10 + 2; }
static int *ended;
__attribute__((destructor)) static void last(void) { if (ended) *ended = 99; }

int constructed(void) { return order; }
int bump(void) { return ++counter; }
int follow(void) { return *pointer; }
int zero_sum(void) {
  int sum = 0;
  for (int i = 0; i < 300; i++) sum += zeros[i]++;
  return sum;
}
int choose(int i) { return table[i](); }
int through_host(int a) { return host_add(a, *third); }
int weak_missing(void) { return nowhere == 0; }
void watch(int *at) { ended = at; }
/* Keeps values in many registers across a thread-local access. */
double busy(double a, double b, long c, long d) {
  double x = a * b;
  long y = c * d;
  int before = counter;
  return x + (double)y + a + b + (double)(c + d) + (counter - before);
}
