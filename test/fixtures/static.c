/* A program against glibc: checks what the kernel hands to a new process. Exits with 42. */
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <unistd.h>

__thread int mine = 5;

static void *other(void *p) {
  (void)p;
  return (void *)(long)++mine;
}

int main(int argc, char **argv, char **envp) {
  if (argc != 3 || strcmp(argv[1], "one") || strcmp(argv[2], "") || argv[3]) return 1;
  if (!getenv("COLOR") || strcmp(getenv("COLOR"), "blue") || !envp[0] || envp[1]) return 2;
  if (getauxval(AT_PAGESZ) != (unsigned long)sysconf(_SC_PAGESIZE)) return 3;
  if (!getauxval(AT_RANDOM) || !getauxval(AT_PHDR)) return 4;
  if (strcmp((char *)getauxval(AT_EXECFN), "/bin/program")) return 5;
  if (((unsigned long)__builtin_frame_address(0) & 15) != 0) return 6;
  void *result = 0;
  pthread_t t;
  mine = 100;
  if (pthread_create(&t, 0, other, 0) || pthread_join(t, &result) || (long)result != 6) return 7;
  char *block = malloc(100000);
  memset(block, 1, 100000);
  free(block);
  puts("libc works");
  return fflush(stdout) ? 8 : 42;
}
