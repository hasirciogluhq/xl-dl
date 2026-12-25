/* A program without a C library whose libraries the kernel links: see linked_a.c and linked_b.c. */
extern int a_value(int);
extern int b_order(void);
extern __thread int a_thread;
extern __thread int b_thread;
__thread int own_thread = 11;
int program_value(void) { return 1000; } /* the libraries call back */

static long call(long n, long a, long b, long c) {
#ifdef __aarch64__
  register long x8 __asm__("x8") = n, x0 __asm__("x0") = a, x1 __asm__("x1") = b, x2 __asm__("x2") = c;
  __asm__ volatile("svc 0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2) : "memory");
  return x0;
#else
  long r;
  __asm__ volatile("syscall" : "=a"(r) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
  return r;
#endif
}
#ifdef __aarch64__
#define SYS_WRITE 64
#define SYS_EXIT 93
#else
#define SYS_WRITE 1
#define SYS_EXIT 60
#endif

static int run(long *stack) {
  if (stack[0] != 3 || ((char *)stack[2])[0] != 'o') return 1;
  if (own_thread != 11 || a_thread != 21 || b_thread != 31) return 2;
  a_thread++;
  if (a_value(1) != 1000 + 22 + 31 + 1) return 3;
  if (b_order() != 21) return 4; /* b's constructor before a's, which needs it */
  call(SYS_WRITE, 1, (long)"linked by the kernel\n", 21);
  return 42;
}

__attribute__((used)) static void begin(long *stack) {
  call(SYS_EXIT, run(stack), 0, 0);
  for (;;) { }
}

#ifdef __aarch64__
__asm__(".globl _start\n_start:\nmov x29, #0\nmov x0, sp\nbl begin\n");
#else
__asm__(".globl _start\n_start:\nxor %ebp, %ebp\nmov %rsp, %rdi\nand $-16, %rsp\ncall begin\n");
#endif
