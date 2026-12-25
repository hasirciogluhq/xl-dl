/* A library with what xlang does not make yet: thread-local variables, constructors, an indirect
   function, a weak reference, and a DT_GNU_HASH table. Built with -nostdlib. */
__thread int counter = 7;
__thread char wide[300];
static __thread int hidden = 3;
int plain = 5;
__thread int *pointer = &plain; /* a relocation in the initial bytes */

int bump(void) { return ++counter; }
int bump_hidden(void) { return ++hidden; }
int follow(void) { return *pointer; }
int wide_sum(void) {
  int sum = 0;
  for (int i = 0; i < 300; i++) sum += wide[i];
  wide[299] = 1;
  return sum;
}
unsigned long wide_place(void) { return (unsigned long)&counter % 4; }

static int order = 0;
__attribute__((constructor(101))) static void first(void) { order = order * 10 + 1; }
__attribute__((constructor(102))) static void second(void) { order = order * 10 + 2; }
int constructed(void) { return order; }

int *farewell;
__attribute__((destructor)) static void last(void) { if (farewell) *farewell = 99; }
void watch(int *where) { farewell = where; }

static int picked(void) { return 1234; }
static void *pick(void) { return picked; }
int indirect(void) __attribute__((ifunc("pick")));
int call_indirect(void) { return indirect(); }

extern int nowhere(void) __attribute__((weak));
int weak_missing(void) { return nowhere == 0; }

/* Keeps values in many registers across a thread-local access. */
double busy(double a, double b, long c, long d) {
  double x = a * b;
  long y = c * d;
  int before = counter;
  return x + (double)y + a + b + (double)(c + d) + (counter - before);
}
