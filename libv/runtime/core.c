/* core.c -- Memory, panics, output and start up of the V run time.
   Copyright (C) 2026 Free Software Foundation, Inc.

This file is part of the GNU V run-time library (libv).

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

#include "v.h"

/* ------------------------------------------------------------------
   Freestanding replacements of C library functions.  */

void *
__v_memcpy (void *dst, const void *src, size_t n)
{
  return __builtin_memcpy (dst, src, n);
}

void *
__v_memmove (void *dst, const void *src, size_t n)
{
  return __builtin_memmove (dst, src, n);
}

void *
__v_memset (void *dst, int c, size_t n)
{
  return __builtin_memset (dst, c, n);
}

int
__v_memcmp (const void *a, const void *b, size_t n)
{
  return __builtin_memcmp (a, b, n);
}

size_t
__v_strlen (const char *s)
{
  size_t n = 0;
  while (s[n])
    n++;
  return n;
}

/* ------------------------------------------------------------------
   Memory.  */

/* The size of N elements of SIZE bytes.  What memory cannot hold panics
   here: a product that wrapped around would make a block that is too small
   for what is then written to it.  */

v_int
__v_size (v_int n, v_int size)
{
  v_int bytes;
  if (V_UNLIKELY (n < 0 || __builtin_mul_overflow (n, size, &bytes)))
    __v_panic_cstr ("out of memory");
  return bytes;
}

void *
__v_alloc (v_int size)
{
  if (V_UNLIKELY (size < 0))
    __v_panic_cstr ("out of memory");
  if (size == 0)
    size = 1;
  void *p = __v_glue_alloc ((size_t) size, 0);
  if (V_UNLIKELY (!p))
    __v_panic_cstr ("out of memory");
  return p;
}

void *
__v_alloc_noscan (v_int size)
{
  if (V_UNLIKELY (size < 0))
    __v_panic_cstr ("out of memory");
  if (size == 0)
    size = 1;
  void *p = __v_glue_alloc ((size_t) size, 1);
  if (V_UNLIKELY (!p))
    __v_panic_cstr ("out of memory");
  return p;
}

void *
__v_realloc (void *p, v_int old_size, v_int size)
{
  if (!p)
    return __v_alloc (size);
  if (V_UNLIKELY (size < 0))
    __v_panic_cstr ("out of memory");
  void *q = __v_glue_realloc (p, (size_t) old_size, (size_t) size);
  if (V_UNLIKELY (!q))
    __v_panic_cstr ("out of memory");
  return q;
}

void
__v_free (void *p)
{
  if (p)
    __v_glue_free (p);
}

void *
__v_memdup (const void *p, v_int size)
{
  void *q = __v_alloc (size);
  if (size > 0)
    __builtin_memcpy (q, p, (size_t) size);
  return q;
}

/* Closures live in executable memory obtained in chunks from the
   environment and are never freed.  The pointers to their environments
   in it are roots of the garbage collector, when there is one.  */

void __v_gc_add_roots (void *lo, void *hi) __attribute__ ((weak));

/* A signal handler that makes a closure runs after the closure that the
   thread that it interrupts is making.  */

void __v_hold_signals (void) __attribute__ ((weak));
void __v_release_signals (void) __attribute__ ((weak));

static volatile int exec_lock;

static void
lock_exec (void)
{
  if (__v_hold_signals)
    __v_hold_signals ();
  while (__atomic_exchange_n (&exec_lock, 1, __ATOMIC_ACQUIRE))
    ;
}

static void
unlock_exec (void)
{
  __atomic_store_n (&exec_lock, 0, __ATOMIC_RELEASE);
  if (__v_release_signals)
    __v_release_signals ();
}

#ifdef V_CLOSURE_THUNKS

/* A closure is a thunk of machine code that loads the closure's
   environment into the static chain register and jumps to its function.
   Thunks come in code areas of CLOSURE_AREA bytes of identical copies,
   which are written once and then made read-only and executable; each
   thunk finds its function and environment at its own offset in the data
   area of CLOSURE_AREA bytes that belongs to its code area.  So no memory
   is writable and executable at once, as W^X systems such as OpenBSD
   demand.  CLOSURE_AREA is a multiple of every page size.

   A region has some data areas and then as many code areas, so that the
   distance between the two of a thunk is the same in all of it.  The
   regions of hosted programs grow, up to what that distance may be, as
   each is a root set of the collector, which takes a limited number of
   them.  */

#define CLOSURE_AREA 65536
#define CLOSURE_SLOT 32
#ifdef LIBV_CORE
#define CLOSURE_MAX_AREAS 1
#elif defined __aarch64__
#define CLOSURE_MAX_AREAS 8
#else
#define CLOSURE_MAX_AREAS 1024
#endif

static uint8_t *thunk_next, *thunk_end;
/* The code areas of the region that were not used yet, and the distance
   from the data of a thunk to its code.  */
static uint8_t *area_next;
static size_t areas_left, thunk_distance;
/* The thunks of released closures, chained through the first word of their
   data slots.  */
static uint8_t *thunk_free;
/* The code of the regions, so that a thunk can be told from any other
   function: it begins at START, and the data of a thunk is DISTANCE bytes
   before it.  Regions after the last that there is room for are left out,
   and their thunks are never given back.  */
#define CLOSURE_REGIONS 64
static struct
{
  uintptr_t start;
  size_t distance;
} thunk_regions[CLOSURE_REGIONS];
static int thunk_region_count;

#ifdef __aarch64__
/* LDR Xt, <PC + OFFSET>.  */
static uint32_t
ldr_literal (unsigned rt, int32_t offset)
{
  return 0x58000000u | (((uint32_t) (offset / 4) & 0x7ffffu) << 5) | rt;
}
#endif

static void
fill_thunks (uint8_t *code, int32_t distance)
{
  for (size_t off = 0; off < CLOSURE_AREA; off += CLOSURE_SLOT)
    {
      uint8_t *t = code + off;
#ifdef __x86_64__
      /* endbr64; mov r10, [rip - AREA + 8 - 11]; jmp [rip - AREA - 17]
	 (each relative to the end of its instruction), where AREA is
	 DISTANCE.  */
      static const uint8_t insns[17] = {
	0xf3, 0x0f, 0x1e, 0xfa, 0x4c, 0x8b, 0x15, 0, 0, 0, 0, 0xff, 0x25,
	0, 0, 0, 0
      };
      int32_t env_disp = -distance + 8 - 11;
      int32_t fn_disp = -distance - 17;
      __builtin_memcpy (t, insns, sizeof insns);
      __builtin_memcpy (t + 7, &env_disp, 4);
      __builtin_memcpy (t + 13, &fn_disp, 4);
      __builtin_memset (t + sizeof insns, 0xcc, CLOSURE_SLOT - sizeof insns);
#else
      /* bti c; ldr x18, env; ldr x16, fn; br x16; brk #0 ...  */
      uint32_t insns[CLOSURE_SLOT / 4];
      insns[0] = 0xd503245fu;
      insns[1] = ldr_literal (18, -distance + 8 - 4);
      insns[2] = ldr_literal (16, -distance - 8);
      insns[3] = 0xd61f0200u;
      for (size_t i = 4; i < CLOSURE_SLOT / 4; i++)
	insns[i] = 0xd4200000u;
      __builtin_memcpy (t, insns, sizeof insns);
#endif
    }
}

/* The data slot of the thunk T, at the distance from which its code reads
   it, which differs from region to region (see fill_thunks).  */

static void **
thunk_slot (uint8_t *t)
{
#ifdef __x86_64__
  int32_t env_disp;
  __builtin_memcpy (&env_disp, t + 7, 4);
  return (void **) (t + (int64_t) env_disp + 3);
#else
  uint32_t ldr;
  __builtin_memcpy (&ldr, t + 4, 4);
  int32_t imm = (int32_t) (((ldr >> 5) & 0x7ffffu) << 13) >> 13;
  return (void **) (t + (int64_t) imm * 4 - 4);
#endif
}

void *
__v_closure_new (void *fn, void *env)
{
  lock_exec ();
  if (thunk_free)
    {
      uint8_t *t = thunk_free;
      void **slot = thunk_slot (t);
      thunk_free = (uint8_t *) slot[0];
      slot[0] = fn;
      slot[1] = env;
      unlock_exec ();
      return t;
    }
  if (thunk_next == thunk_end)
    {
      const char *err = NULL;
#ifdef LIBV_CORE
      if (!__v_glue_alloc_exec)
	err = "closures need the __v_glue_alloc_exec glue function";
#endif
      if (!err && areas_left == 0)
	{
	  size_t n = thunk_distance / CLOSURE_AREA * 2;
	  n = n < 1 ? 1 : n > CLOSURE_MAX_AREAS ? CLOSURE_MAX_AREAS : n;
	  uint8_t *data = (uint8_t *) __v_glue_alloc_exec (2 * n
							   * CLOSURE_AREA);
	  if (!data && n > 1)
	    {
	      n = 1;
	      data = (uint8_t *) __v_glue_alloc_exec (2 * CLOSURE_AREA);
	    }
	  if (data)
	    {
	      areas_left = n;
	      thunk_distance = n * CLOSURE_AREA;
	      area_next = data + thunk_distance;
	      if (thunk_region_count < CLOSURE_REGIONS)
		{
		  thunk_regions[thunk_region_count].start
		    = (uintptr_t) area_next;
		  thunk_regions[thunk_region_count].distance = thunk_distance;
		  thunk_region_count++;
		}
	      if (__v_gc_add_roots)
		__v_gc_add_roots (data, area_next);
	    }
	  else
	    err = "cannot allocate memory for closures";
	}
      if (!err)
	{
	  uint8_t *code = area_next;
	  area_next += CLOSURE_AREA;
	  areas_left--;
	  fill_thunks (code, (int32_t) thunk_distance);
	  __builtin___clear_cache ((char *) code,
				   (char *) code + CLOSURE_AREA);
#ifdef LIBV_CORE
	  if (__v_glue_protect_exec)
#endif
	    if (__v_glue_protect_exec (code, CLOSURE_AREA) != 0)
	      err = "cannot make the code of closures executable";
	  thunk_next = code;
	  thunk_end = code + CLOSURE_AREA;
	}
      if (err)
	{
	  thunk_next = thunk_end = NULL;
	  unlock_exec ();
	  __v_panic_cstr (err);
	}
    }
  uint8_t *t = thunk_next;
  thunk_next += CLOSURE_SLOT;
  void **slot = (void **) (t - thunk_distance);
  slot[0] = fn;
  slot[1] = env;
  unlock_exec ();
  return t;
}

/* Gives back the thunk of CLOSURE, a closure that the compiler knows
   nothing calls any more: a new closure takes it, and what the closure
   captured is no longer kept by it.  A function that is no thunk, as one
   that captures nothing at run time is, and a thunk given back already, are
   left alone.  */

void
__v_closure_release (void *closure)
{
  uintptr_t t = (uintptr_t) closure;
  if (!t)
    return;
  lock_exec ();
  for (int i = 0; i < thunk_region_count; i++)
    if (t >= thunk_regions[i].start
	&& t - thunk_regions[i].start < thunk_regions[i].distance)
      {
	void **slot = (void **) (t - thunk_regions[i].distance);
	/* A live closure has an environment.  */
	if ((t - thunk_regions[i].start) % CLOSURE_SLOT == 0 && slot[1])
	  {
	    slot[0] = thunk_free;
	    slot[1] = NULL;
	    thunk_free = (uint8_t *) closure;
	  }
	break;
      }
  unlock_exec ();
}

#else

/* GCC's trampolines are not given back.  */

void
__v_closure_release (void *t)
{
  (void) t;
}

#endif

/* Memory for one of GCC's trampolines, which gvc writes there.  */

static uint8_t *exec_chunk;
static size_t exec_left;

void *
__v_closure_alloc (v_int size)
{
  size_t sz = ((size_t) size + 63) & ~(size_t) 63;
  lock_exec ();
  if (exec_left < sz)
    {
      /* Larger ones each time, for the collector, as above.  */
      static size_t chunk = 32 * 1024;
#ifdef LIBV_CORE
      chunk = 64 * 1024;
#else
      if (chunk < 64 * 1024 * 1024)
	chunk *= 2;
#endif
      if (chunk < sz)
	chunk = sz;
#ifdef LIBV_CORE
      if (!__v_glue_alloc_exec)
	{
	  unlock_exec ();
	  __v_panic_cstr ("closures need the __v_glue_alloc_exec glue "
			  "function");
	}
#endif
      exec_chunk = (uint8_t *) __v_glue_alloc_exec (chunk);
      if (!exec_chunk)
	{
	  unlock_exec ();
	  __v_panic_cstr ("cannot allocate executable memory for a closure");
	}
      exec_left = chunk;
      if (__v_gc_add_roots)
	__v_gc_add_roots (exec_chunk, exec_chunk + chunk);
    }
  void *p = exec_chunk;
  exec_chunk += sz;
  exec_left -= sz;
  unlock_exec ();
  return p;
}

/* ------------------------------------------------------------------
   Start up and shut down.  */

int __v_argc;
char **__v_argv;
int __v_gc_mode;

#define MAX_CLEANUPS 256
static void (*cleanups[MAX_CLEANUPS]) (void);
static int n_cleanups;

void __v_gc_init (int gc_mode) __attribute__ ((weak));

/* The program was compiled with debug information.  */
int __v_debug_build;

/* Without a garbage collector, a growing array frees the storage that it
   leaves, as with the official V compiler's -gc none.  */
int __v_free_on_growth;

/* Whether the program was compiled with -fv-issue-compatible.  */

bool
__v_issue_compatible (void)
{
  return __v_free_on_growth;
}

void
__v_rt_init (int argc, void *argv, int gc_mode)
{
  static int done;
  if (done)
    return;
  done = 1;
  __v_argc = argc;
  __v_argv = (char **) argv;
  /* Bit 8 of GC_MODE says that the program has debug information, and bit
     9 that growing arrays free their old storage without a garbage
     collector.  */
  __v_debug_build = (gc_mode >> 8) & 1;
  __v_free_on_growth = (gc_mode >> 9) & 1;
  gc_mode &= 0xff;
  __v_gc_mode = gc_mode;
  if (__v_gc_init)
    __v_gc_init (gc_mode);
}

void
__v_register_cleanup (void (*fn) (void))
{
  if (n_cleanups < MAX_CLEANUPS)
    cleanups[n_cleanups++] = fn;
}

void
__v_rt_cleanup (void)
{
  while (n_cleanups > 0)
    {
      void (*fn) (void) = cleanups[--n_cleanups];
      fn ();
    }
}

/* ------------------------------------------------------------------
   Output and panics.  */

void
__v_write_cstr (int fd, const char *s)
{
  __v_glue_write (fd, s, __v_strlen (s));
}

void
__v_print (v_string s, int fd, int nl)
{
  if (nl)
    {
      /* One write call so that lines from threads do not interleave.  */
      if (s.len < 1024)
	{
	  char buf[1025];
	  if (s.len > 0)
	    __builtin_memcpy (buf, s.str, (size_t) s.len);
	  buf[s.len] = '\n';
	  __v_glue_write (fd, buf, (size_t) s.len + 1);
	  return;
	}
      __v_glue_write (fd, s.str, (size_t) s.len);
      __v_glue_write (fd, "\n", 1);
      return;
    }
  if (s.len > 0)
    __v_glue_write (fd, s.str, (size_t) s.len);
}

void
__v_exit (int code)
{
  __v_rt_cleanup ();
  __v_glue_exit (code);
}

/* Panics.  When the program calls recover() (panic.c is linked in), a
   panic unwinds the stack, running the pending defers; otherwise, or if
   nothing recovers it, it prints its message and exits.  */

void __v_panic_unwind (v_string msg) __attribute__ ((weak));
/* The stack trace of hosted programs (backtrace.c).  */
void __v_panic_capture (void) __attribute__ ((weak));
void __v_panic_report (void) __attribute__ ((weak));
bool __v_backtrace_print (v_int skip) __attribute__ ((weak));

/* print_backtrace: false when the program has no stack traces.  */

bool
__v_print_backtrace (v_int skip)
{
  return __v_backtrace_print ? __v_backtrace_print (skip) : false;
}


/* Where the current panic() was called, for the report.  Like the str()
   stack below, it is not thread local in the core, as freestanding
   programs, such as kernels, may have no thread local storage.  */
#ifdef LIBV_CORE
static v_string panic_file, panic_fn;
static v_int panic_line;
#else
static __thread v_string panic_file, panic_fn;
static __thread v_int panic_line;
#endif

void
__v_panic_print (v_string msg)
{
  __v_write_cstr (2, "V panic: ");
  __v_print (msg, 2, 1);
  if (panic_line > 0)
    {
      __v_write_cstr (2, "     at: ");
      __v_print (panic_file, 2, 0);
      __v_write_cstr (2, ":");
      __v_print (__v_i64_str (panic_line), 2, 0);
      __v_write_cstr (2, " in ");
      __v_print (panic_fn, 2, 1);
    }
  if (__v_panic_report)
    __v_panic_report ();
}

void
__v_panic_at (v_string msg, v_string file, v_int line, v_string fn)
{
  panic_file = file;
  panic_line = line;
  panic_fn = fn;
  __v_panic (msg);
}

void
__v_panic (v_string msg)
{
  if (__v_panic_capture)
    __v_panic_capture ();
  if (__v_panic_unwind)
    __v_panic_unwind (msg);
  __v_panic_print (msg);
  __v_glue_exit (1);
}

static v_string
cat (int n, const v_string *parts)
{
  return __v_string_concat_n (n, parts);
}

void
__v_panic_cstr (const char *msg)
{
  panic_line = 0;
  __v_panic (__v_string_from_cstr (msg));
}

/* Run-time errors, worded as V's library words them.  KIND says what
   was indexed.  */

void
__v_panic_index (v_int idx, v_int len, int kind)
{
  panic_line = 0;
  /* With 16, IDX has a 64-bit unsigned type, shown as such by the
     messages of fixed arrays and strings.  */
  bool is_unsigned = (kind & 16) != 0;
  kind &= ~16;
  v_string shown = is_unsigned ? __v_u64_str ((uint64_t) idx)
		   : __v_i64_str (idx);
  if (kind == 2)
    {
      v_string parts[5] = { V_LIT ("fixed array index out of range (index: "),
			    shown, V_LIT (", len: "),
			    __v_i64_str (len), V_LIT (")") };
      __v_panic (cat (5, parts));
    }
  if (kind == 3 && is_unsigned)
    {
      v_string parts[4] = { V_LIT ("string index out of range(idx,s.len): "),
			    shown, V_LIT (", "), __v_i64_str (len) };
      __v_panic (cat (4, parts));
    }
  static const char *const what[] = {
    "array.get: index out of range (i,a.len):",
    "array.set: index out of range (i,a.len):",
    "",
    "string index out of range(idx,s.len):",
    "array.delete: index out of range (i,a.len):",
    "array.insert: index out of range (i,a.len):"
  };
  const char *w = kind >= 0 && kind <= 5 ? what[kind] : what[0];
  v_string parts[4] = { __v_string_from_cstr (w), __v_i64_str (idx),
			V_LIT (", "), __v_i64_str (len) };
  __v_panic (cat (4, parts));
}

void
__v_panic_slice (v_int lo, v_int hi, v_int len)
{
  panic_line = 0;
  if (lo > hi)
    {
      v_string parts[4] = { V_LIT ("array.slice: invalid slice index "
				   "(start>end):"), __v_i64_str (lo),
			    V_LIT (", "), __v_i64_str (hi) };
      __v_panic (cat (4, parts));
    }
  if (lo < 0)
    {
      v_string parts[3] = { V_LIT ("array.slice: invalid slice index ("),
			    __v_i64_str (lo), V_LIT (" < 0)") };
      __v_panic (cat (3, parts));
    }
  v_string parts[5] = { V_LIT ("array.slice: slice bounds out of range ("),
			__v_i64_str (hi), V_LIT (" >= "), __v_i64_str (len),
			V_LIT (")") };
  __v_panic (cat (5, parts));
}

void
__v_panic_substr (v_int lo, v_int hi, v_string s)
{
  panic_line = 0;
  v_string parts[8] = { V_LIT ("substr("), __v_i64_str (lo), V_LIT (", "),
			__v_i64_str (hi), V_LIT (") out of bounds (len="),
			__v_i64_str (s.len), V_LIT (") s="), s };
  __v_panic (cat (8, parts));
}

void
__v_panic_div0 (void)
{
  panic_line = 0;
  __v_panic (V_LIT ("division by zero"));
}

void
__v_panic_mod0 (void)
{
  panic_line = 0;
  __v_panic (V_LIT ("modulo by zero"));
}

void
__v_panic_as (v_string have, v_string want)
{
  panic_line = 0;
  v_string parts[5] = { V_LIT ("as cast: cannot cast `"), have,
			V_LIT ("` to `"), want, V_LIT ("`") };
  __v_panic (cat (5, parts));
}

/* An `as` cast of an interface value whose method table is ITAB to the
   type WANT failed: name the type that it holds.  */

void
__v_panic_as_iface (const void *itab, v_string want)
{
  const v_typeinfo *t = itab ? *(const v_typeinfo *const *) itab : NULL;
  __v_panic_as (t ? t->qname : V_LIT ("nil"), want);
}

void
__v_panic_none (v_string what)
{
  panic_line = 0;
  v_string parts[2] = { what, V_LIT (": none") };
  __v_panic (cat (2, parts));
}

void
__v_panic_err (v_string what, v_string err)
{
  panic_line = 0;
  v_string parts[3] = { what, V_LIT (": "), err };
  __v_panic (cat (3, parts));
}

static void
write_int (int fd, int64_t v)
{
  v_string s = __v_i64_str (v);
  __v_print (s, fd, 0);
}

void
__v_assert_failed (v_string file, v_int line, v_string fn, v_string expr,
		   v_string llabel, v_string left, v_string rlabel,
		   v_string right, v_string msg, int flags)
{
  __v_print (file, 2, 0);
  __v_write_cstr (2, ":");
  write_int (2, line);
  __v_write_cstr (2, ": FAIL: fn ");
  __v_print (fn, 2, 0);
  __v_write_cstr (2, ": assert ");
  __v_print (expr, 2, 1);
  if (flags & 1)
    {
      /* A side shows as its source, and its value when they differ.  */
      __v_write_cstr (2, "   left value: ");
      __v_print (llabel, 2, 0);
      if (!__v_string_eq (llabel, left))
	{
	  __v_write_cstr (2, " = ");
	  __v_print (left, 2, 0);
	}
      __v_write_cstr (2, "\n  right value: ");
      __v_print (rlabel, 2, 0);
      if (!__v_string_eq (rlabel, right))
	{
	  __v_write_cstr (2, " = ");
	  __v_print (right, 2, 0);
	}
      __v_write_cstr (2, "\n");
    }
  if (flags & 2)
    {
      __v_write_cstr (2, "      message: ");
      __v_print (msg, 2, 1);
    }
  if (!(flags & 4))
    __v_panic (V_LIT ("Assertion failed..."));
}

/* ------------------------------------------------------------------
   Arithmetic helpers.  */

int64_t
__v_ipow (int64_t base, int64_t exp)
{
  if (exp < 0)
    {
      if (base == 1)
	return 1;
      if (base == -1)
	return (exp & 1) ? -1 : 1;
      return 0;
    }
  uint64_t r = 1, b = (uint64_t) base;
  while (exp)
    {
      if (exp & 1)
	r *= b;
      b *= b;
      exp >>= 1;
    }
  return (int64_t) r;
}

uint64_t
__v_upow (uint64_t base, uint64_t exp)
{
  uint64_t r = 1;
  while (exp)
    {
      if (exp & 1)
	r *= base;
      base *= base;
      exp >>= 1;
    }
  return r;
}

#ifndef LIBV_NO_FLOAT

/* pow without the C library: exact for integral exponents, otherwise
   exp(y * log(x)) computed with the series below.  */

static double
v_log (double x)
{
  /* Reduce x = m * 2^e with m in [sqrt(1/2), sqrt(2)).  */
  union { double d; uint64_t u; } u = { x };
  int e = (int) ((u.u >> 52) & 0x7ff) - 1023;
  u.u = (u.u & 0x000fffffffffffffULL) | 0x3ff0000000000000ULL;
  double m = u.d;
  if (m > 1.4142135623730951)
    {
      m *= 0.5;
      e++;
    }
  double s = (m - 1) / (m + 1);
  double s2 = s * s;
  double r = 0, term = s;
  for (int k = 1; k < 60; k += 2)
    {
      r += term / k;
      term *= s2;
    }
  return 2 * r + e * 0.69314718055994530942;
}

static double
v_floor (double x)
{
  if (x >= 9.2e18 || x <= -9.2e18 || x != x)
    return x;
  int64_t i = (int64_t) x;
  double d = (double) i;
  return d > x ? d - 1 : d;
}

static double
v_ldexp (double x, int e)
{
  /* Scale in steps to stay within the exponent range.  */
  while (e > 1000)
    {
      x *= 0x1p1000;
      e -= 1000;
    }
  while (e < -1000)
    {
      x *= 0x1p-1000;
      e += 1000;
    }
  union { double d; uint64_t u; } f;
  f.u = (uint64_t) (e + 1023) << 52;
  return x * f.d;
}

static double
v_exp (double x)
{
  if (x > 709.8)
    return __builtin_inf ();
  if (x < -745.2)
    return 0.0;
  /* x = k ln2 + r.  */
  double kf = v_floor (x / 0.69314718055994530942 + 0.5);
  int k = (int) kf;
  double r = x - kf * 0.69314718055994530942;
  double sum = 1, term = 1;
  for (int i = 1; i < 30; i++)
    {
      term *= r / i;
      sum += term;
    }
  return v_ldexp (sum, k);
}

double
__v_fpow (double base, double exp)
{
  if (exp == 0)
    return 1;
  if (__builtin_fabs (exp) < 1e18 && exp == v_floor (exp))
    {
      int64_t n = (int64_t) exp;
      int neg = n < 0;
      uint64_t un = neg ? (uint64_t) -n : (uint64_t) n;
      double r = 1, b = base;
      while (un)
	{
	  if (un & 1)
	    r *= b;
	  b *= b;
	  un >>= 1;
	}
      return neg ? 1 / r : r;
    }
  if (base < 0)
    return __builtin_nan ("");
  if (base == 0)
    return exp > 0 ? 0 : __builtin_inf ();
  return v_exp (exp * v_log (base));
}

#endif /* !LIBV_NO_FLOAT */

/* Optional glue: without a time zone, local time is UTC.  */

__attribute__ ((weak)) int
__v_glue_utc_offset (int64_t unix_seconds)
{
  (void) unix_seconds;
  return 0;
}

/* input_character() of the builtin module: a byte of the standard input,
   or -1 at its end or without the input glue.  */

v_int
__v_input_char (void)
{
  unsigned char c;
#ifdef LIBV_CORE
  if (!__v_glue_read)
    return -1;
#endif
  return __v_glue_read (0, &c, 1) == 1 ? c : -1;
}

#ifdef LIBV_CORE
/* A freestanding program has no process, error strings or garbage
   collector of the run time's.  */

/* What the time module asks of the files and of the environment of a
   hosted program: a freestanding one has none.  */

v_string
__v_os_getenv (v_string key, bool *found)
{
  (void) key;
  *found = false;
  return V_LIT ("");
}

v_int
__v_os_access (v_string path, int mode)
{
  (void) path;
  (void) mode;
  return -1;
}

v_string
__v_os_readlink (v_string path, v_int *err)
{
  (void) path;
  *err = 2;
  return V_LIT ("");
}

v_array
__v_read_file_bytes (v_string path, bool *ok)
{
  (void) path;
  *ok = false;
  return __v_array_new (0, 0, 1, 1);
}

v_string
__v_strftime (v_string fmt, int64_t unix_seconds)
{
  (void) fmt;
  (void) unix_seconds;
  return V_LIT ("");
}

/* at_exit() of the builtin module, which needs a C library.  */

int
__v_at_exit (void (*fn) (void))
{
  (void) fn;
  return INT32_MIN;
}

static void
no_gc_warnings (char *msg, uintptr_t arg)
{
  (void) msg;
  (void) arg;
}

void *
__v_gc_get_warn_proc (void)
{
  return (void *) no_gc_warnings;
}

void
__v_gc_set_warn_proc (void *cb)
{
  (void) cb;
}

uint64_t
__v_getpid (void)
{
  return 0;
}

uint64_t
__v_gettid (void)
{
  return 0;
}

const char *
__v_strerror (int errnum)
{
  (void) errnum;
  return 0;
}

int
__v_gc_is_enabled (void)
{
  return 0;
}

void
__v_gc_collect (void)
{
}

void
__v_gc_set_enabled (int on)
{
  (void) on;
}

void
__v_gc_heap_usage (uint64_t out[5])
{
  for (int i = 0; i < 5; i++)
    out[i] = 0;
}

uint64_t
__v_gc_memory_use (void)
{
  return 0;
}

void *
__v_alloc_uncollectable (v_int size)
{
  return __v_alloc (size);
}

void *
__v_gc_weak_new (void *target)
{
  (void) target;
  return 0;
}

void *
__v_gc_weak_get (void *cell)
{
  return *(void **) cell;
}
#endif

/* arguments(): the command line arguments, the program name first.  */

v_array
__v_arguments (void)
{
  v_array a = __v_array_new (0, __v_argc, sizeof (v_string), 0);
  for (int i = 0; i < __v_argc; i++)
    {
      v_string s = __v_string_from_cstr (__v_argv[i]);
      __v_array_push (&a, &s, sizeof (v_string));
    }
  return a;
}

/* The references being printed, innermost last: printing a reference
   that is already on the way prints `<circular>' instead of recursing
   for ever, as V's documentation says.  */

#define STR_STACK_MAX 256
#ifdef LIBV_CORE
static const void *str_stack[STR_STACK_MAX];
static int str_depth;
#else
static __thread const void *str_stack[STR_STACK_MAX];
static __thread int str_depth;
#endif

/* Whether the interface value at P holds nothing: a zero interface, as
   one that a struct literal leaves out.  */

bool
__v_iface_nil (const void *p)
{
  return ((void *const *) p)[1] == NULL;
}

/* The index of the type that the interface value at P holds, as
   `typeof(T).idx` has it, a hash of its name, or 0 if it holds
   nothing.  */

v_int
__v_iface_type_idx (const void *p)
{
  const void *itab = ((void *const *) p)[1];
  if (!itab)
    return 0;
  const v_typeinfo *t = *(const v_typeinfo *const *) itab;
  /* As the front end has it: the builtin types have the official
     compiler's fixed indexes, the others a hash of their name, to which a
     reference adds 65536 times its depth.  */
  static const struct { const char *name; v_int idx; } fixed[] = {
    { "voidptr", 2 }, { "i8", 5 }, { "i16", 6 }, { "i32", 7 }, { "int", 8 },
    { "i64", 9 }, { "isize", 10 }, { "u8", 11 }, { "u16", 12 }, { "u32", 13 },
    { "u64", 14 }, { "uint", 15 }, { "usize", 15 }, { "f32", 16 },
    { "f64", 17 }, { "char", 18 }, { "bool", 19 }, { "none", 20 },
    { "string", 21 }, { "rune", 22 } };
  v_int depth = 0;
  while (depth < t->name.len && t->name.str[depth] == '&')
    depth++;
  for (unsigned k = 0; k < sizeof fixed / sizeof fixed[0]; k++)
    {
      const char *f = fixed[k].name;
      v_int i = depth;
      while (i < t->name.len && *f && t->name.str[i] == (unsigned char) *f)
	i++, f++;
      if (i == t->name.len && !*f)
	return fixed[k].idx + (depth << 16);
    }
  uint32_t h = 2166136261u;
  for (v_int i = depth; i < t->name.len; i++)
    h = (h ^ t->name.str[i]) * 16777619u;
  h = (h ^ h >> 15) & 0x7f00ffff;
  return (v_int) (h < 64 ? h + 64 : h) + (depth << 16);
}

int
__v_str_enter (const void *p)
{
  for (int i = 0; i < str_depth; i++)
    if (str_stack[i] == p)
      return 1;
  if (str_depth < STR_STACK_MAX)
    str_stack[str_depth++] = p;
  return 0;
}

void
__v_str_leave (const void *p)
{
  if (str_depth > 0 && str_stack[str_depth - 1] == p)
    str_depth--;
}
