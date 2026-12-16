/* Glue for the freestanding V tests: see hello-1.v.  */
/* Glue for a freestanding V program on x86-64 Linux, without any C
   library: raw system calls and a bump allocator.  */
#include <stddef.h>
#include <stdint.h>

static long
sys3 (long n, long a, long b, long c)
{
  long r;
  __asm__ volatile ("syscall" : "=a" (r) : "a" (n), "D" (a), "S" (b), "d" (c)
		    : "rcx", "r11", "memory");
  return r;
}

void *memcpy (void *d, const void *s, size_t n)
{
  unsigned char *dp = d; const unsigned char *sp = s;
  while (n--) *dp++ = *sp++;
  return d;
}
void *memmove (void *d, const void *s, size_t n)
{
  unsigned char *dp = d; const unsigned char *sp = s;
  if (dp < sp) while (n--) *dp++ = *sp++;
  else { dp += n; sp += n; while (n--) *--dp = *--sp; }
  return d;
}
void *memset (void *d, int c, size_t n)
{
  unsigned char *dp = d;
  while (n--) *dp++ = (unsigned char) c;
  return d;
}
int memcmp (const void *a, const void *b, size_t n)
{
  const unsigned char *x = a, *y = b;
  for (; n; n--, x++, y++)
    if (*x != *y) return *x - *y;
  return 0;
}
size_t strlen (const char *s) { size_t n = 0; while (s[n]) n++; return n; }

static unsigned char heap[16 << 20];
static size_t heap_used;

void *__v_glue_alloc (size_t size, int noscan)
{
  (void) noscan;
  size = (size + 15) & ~(size_t) 15;
  if (heap_used + size > sizeof heap) { sys3 (1, 2, (long) "out of memory\n", 14); sys3 (231, 1, 0, 0); }
  void *p = heap + heap_used;
  heap_used += size;
  return p;   /* The heap is zeroed BSS and never reused.  */
}
void *__v_glue_realloc (void *p, size_t old, size_t n)
{
  void *q = __v_glue_alloc (n, 0);
  if (p) memcpy (q, p, old < n ? old : n);
  return q;
}
void __v_glue_free (void *p) { (void) p; }
void __v_glue_write (int fd, const void *buf, size_t len) { sys3 (1, fd, (long) buf, (long) len); }
__attribute__ ((noreturn)) void __v_glue_exit (int code) { for (;;) sys3 (231, code, 0, 0); }

int main (int argc, char **argv);

__attribute__ ((naked, noreturn)) void _start (void)
{
  __asm__ ("xor %rbp, %rbp\n\t"
	   "mov (%rsp), %rdi\n\t"
	   "lea 8(%rsp), %rsi\n\t"
	   "and $-16, %rsp\n\t"
	   "call fs_start\n\t");
}

__attribute__ ((used, noreturn)) void fs_start (long argc, char **argv)
{
  __v_glue_exit (main ((int) argc, argv));
}
