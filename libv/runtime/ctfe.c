/* Compile-time evaluation support of the V runtime.
   Copyright (C) 2026 Free Software Foundation, Inc.

This file is part of the GNU V runtime library (libv).

Libv is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free
Software Foundation; either version 3, or (at your option) any later
version.

Libv is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

Under Section 7 of GPL version 3, you are granted additional
permissions described in the GCC Runtime Library Exception, version
3.1, as published by the Free Software Foundation.

You should have received a copy of the GNU General Public License and
a copy of the GCC Runtime Library Exception along with this program;
see the files COPYING3 and COPYING.RUNTIME respectively.  If not, see
<http://www.gnu.org/licenses/>.  */

/* The V front end evaluates $comptime(...) requests by compiling the
   module being compiled into a helper program (-fv-ctfe) and running it.
   The helper writes the value of each request to the file named by the
   V_CTFE_OUT environment variable, in a simple text format that the
   front end reads back:

     R <index>          a request starts
     E <index>          ... and completed
     i <n> / u <n>      integers (decimal)
     w <hi> <lo>        128-bit integers (hexadecimal limbs)
     f <bits>           floats (hexadecimal IEEE bits)
     s <len> <bytes>    strings (raw bytes)
     a <n> ...          arrays, followed by N values
     m <n> ...          maps, followed by N keys and values
     t <n> ...          structs, followed by N field values
     o ... / n          options: present (with the value) or none
     v <k> ...          sum types: variant K and its value
     F <len> <bytes>    the request cannot be embedded: why  */

#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include <sys/resource.h>
#include "v.h"

static FILE *ctfe_out;

/* How much memory an evaluation may use.  */
#define CTFE_MEMORY ((rlim_t) 4 << 30)

/* Evaluation that does not finish must not hang the compiler, nor use up the
   machine's memory: the front end gives each helper program V_CTFE_CPU
   seconds of CPU time.  The constants are initialized before the first
   request, so this comes before main.  */

static void __attribute__ ((constructor))
limit_evaluation (void)
{
  const char *cpu = getenv ("V_CTFE_CPU");
  if (!cpu)
    return;
  struct rlimit rl;
  long secs = atol (cpu);
  if (secs > 0)
    {
      rl.rlim_cur = (rlim_t) secs;
      rl.rlim_max = (rlim_t) secs + 1;
      setrlimit (RLIMIT_CPU, &rl);
    }
#ifdef RLIMIT_AS
  int memory = RLIMIT_AS;
#else
  int memory = RLIMIT_DATA;
#endif
  if (sizeof (void *) > 4 && getrlimit (memory, &rl) == 0
      && (rl.rlim_cur == RLIM_INFINITY || rl.rlim_cur > CTFE_MEMORY))
    {
      rl.rlim_cur = CTFE_MEMORY;
      setrlimit (memory, &rl);
    }
}

static FILE *
out (void)
{
  if (!ctfe_out)
    {
      const char *path = getenv ("V_CTFE_OUT");
      ctfe_out = path ? fopen (path, "wb") : NULL;
      if (!ctfe_out)
	{
	  fputs ("gvc compile-time evaluation: cannot open V_CTFE_OUT\n",
		 stderr);
	  exit (3);
	}
    }
  return ctfe_out;
}

void
__v_ctfe_req (v_int idx)
{
  fprintf (out (), "R %" PRIdPTR "\n", (intptr_t) idx);
  fflush (ctfe_out);
}

void
__v_ctfe_done (v_int idx)
{
  fprintf (out (), "\nE %" PRIdPTR "\n", (intptr_t) idx);
  fflush (ctfe_out);
}

void
__v_ctfe_i (int64_t v)
{
  fprintf (out (), "i %" PRId64 " ", v);
}

void
__v_ctfe_u (uint64_t v)
{
  fprintf (out (), "u %" PRIu64 " ", v);
}

void
__v_ctfe_w (uint64_t hi, uint64_t lo)
{
  fprintf (out (), "w %" PRIx64 " %" PRIx64 " ", hi, lo);
}

void
__v_ctfe_f (uint64_t bits)
{
  fprintf (out (), "f %" PRIx64 " ", bits);
}

void
__v_ctfe_s (v_string s)
{
  FILE *f = out ();
  fprintf (f, "s %" PRIdPTR " ", (intptr_t) s.len);
  if (s.len > 0)
    fwrite (s.str, 1, (size_t) s.len, f);
  fputc (' ', f);
}

void
__v_ctfe_tag (v_int c, v_int n)
{
  fprintf (out (), "%c %" PRIdPTR " ", (int) c, (intptr_t) n);
}

void
__v_ctfe_array (v_array *a, void (*ser) (void *))
{
  fprintf (out (), "a %" PRIdPTR " ", (intptr_t) a->len);
  for (v_int i = 0; i < a->len; i++)
    ser ((uint8_t *) a->data + i * a->element_size);
}

void
__v_ctfe_fixed (void *p, v_int n, v_int esize, void (*ser) (void *))
{
  fprintf (out (), "a %" PRIdPTR " ", (intptr_t) n);
  for (v_int i = 0; i < n; i++)
    ser ((uint8_t *) p + i * esize);
}

extern v_int __v_map_len (void *);
extern v_int __v_map_next (void *, v_int, void **, void **);

void
__v_ctfe_map (void *m, void (*kser) (void *), void (*vser) (void *))
{
  fprintf (out (), "m %" PRIdPTR " ", (intptr_t) __v_map_len (m));
  void *k, *v;
  for (v_int i = __v_map_next (m, 0, &k, &v); i >= 0;
       i = __v_map_next (m, i, &k, &v))
    {
      kser (k);
      vser (v);
    }
}

/* The value of the request cannot be embedded in the program.  */

void
__v_ctfe_fail (v_string why)
{
  FILE *f = out ();
  fprintf (f, "F %" PRIdPTR " ", (intptr_t) why.len);
  fwrite (why.str, 1, (size_t) why.len, f);
  fputc ('\n', f);
  fclose (f);
  exit (4);
}

void
__v_ctfe_finish (void)
{
  if (ctfe_out)
    fclose (ctfe_out);
  ctfe_out = NULL;
}
