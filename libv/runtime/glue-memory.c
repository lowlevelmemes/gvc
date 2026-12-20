/* glue-memory.c -- Hosted memory glue of the V run time, with optional
   Boehm garbage collection.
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

#include "config.h"
#include "v.h"
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#ifdef LIBV_WITH_GC
#define GC_THREADS 1
#include <gc/gc.h>
#endif

/* 0: use the garbage collector, 1: plain malloc.  */
static int use_gc;

/* A handler of V code may allocate, also when the signal interrupts an
   allocation of its thread, of which the lists are then halfway changed.  The
   handlers of such signals run once that is done.  */

static __thread volatile int allocating;
static __thread volatile uint64_t late_signals;

/* Whether the handler of SIG, which has just interrupted the calling thread,
   has to wait: it is then called after the allocation.  */

bool
__v_glue_signal_later (int sig)
{
  if (!allocating || sig <= 0 || sig > 64)
    return false;
  late_signals |= (uint64_t) 1 << (sig - 1);
  return true;
}

/* As the system has it, the handler of a signal is not interrupted by the same
   signal, which comes after it.  One that started between the end of an
   allocation and this function leaves the signals that waited for that to the
   code that it interrupted.  */

static void __attribute__ ((noinline))
run_late_signals (void)
{
  uint64_t set, blocked = 0;
  while ((set = __atomic_exchange_n (&late_signals, 0, __ATOMIC_RELAXED)) != 0)
    for (int sig = 1; sig <= 64; sig++)
      if (set & ((uint64_t) 1 << (sig - 1)))
	{
	  sigset_t own, old;
	  sigemptyset (&own);
	  sigaddset (&own, sig);
	  pthread_sigmask (SIG_BLOCK, &own, &old);
	  if (sigismember (&old, sig) == 1)
	    {
	      blocked |= (uint64_t) 1 << (sig - 1);
	      continue;
	    }
	  __v_run_signal_handler (sig);
	  pthread_sigmask (SIG_SETMASK, &old, 0);
	}
  if (blocked)
    __atomic_fetch_or (&late_signals, blocked, __ATOMIC_RELAXED);
}

static inline void
begin_alloc (void)
{
  allocating++;
  __atomic_signal_fence (__ATOMIC_SEQ_CST);
}

static inline void
end_alloc (void)
{
  __atomic_signal_fence (__ATOMIC_SEQ_CST);
  allocating--;
  __atomic_signal_fence (__ATOMIC_SEQ_CST);
  if (__builtin_expect (late_signals != 0, 0) && !allocating)
    run_late_signals ();
}

/* The same for other code that a handler must not find half done.  */

void
__v_hold_signals (void)
{
  begin_alloc ();
}

void
__v_release_signals (void)
{
  end_alloc ();
}

static void no_gc_warnings (char *msg, uintptr_t arg);

void
__v_gc_init (int gc_mode)
{
#ifdef LIBV_WITH_GC
  if (gc_mode == 0)
    {
      /* The collector stops threads with two signals, which are by default
	 ones that V programs can handle by their names in os.Signal, such
	 as SIGUSR1 and SIGUSR2 on FreeBSD.  Take others.  Linux has none
	 to spare: its real-time signals fail when too many signals of the
	 user are pending, so __v_os_signal shares the default ones.  */
#if defined(__OpenBSD__)
      GC_set_suspend_signal (SIGEMT);
      GC_set_thr_restart_signal (SIGINFO);
#elif defined(SIGRTMIN) && !defined(__linux__)
      GC_set_suspend_signal (SIGRTMIN + 6);
      GC_set_thr_restart_signal (SIGRTMIN + 5);
#endif
      GC_INIT ();
      GC_allow_register_threads ();
      /* As with the official compiler, the collector's warnings are
	 silent unless gc_set_warn_proc sets a function for them.  */
      GC_set_warn_proc ((GC_warn_proc) no_gc_warnings);
      use_gc = 1;
    }
#else
  (void) gc_mode;
#endif
}

int
__v_glue_gc_enabled (void)
{
  return use_gc;
}

/* Returns 1 if the collector stops threads with the signal SIG, 2 if it lets
   them go on with it, and else 0.  */
int
__v_gc_uses_signal (int sig)
{
#ifdef LIBV_WITH_GC
  if (use_gc)
    return sig == GC_get_suspend_signal () ? 1
	   : sig == GC_get_thr_restart_signal () ? 2 : 0;
#endif
  (void) sig;
  return 0;
}

/* The builtin module's gc_* functions.  */

int
__v_gc_is_enabled (void)
{
#ifdef LIBV_WITH_GC
  return use_gc && !GC_is_disabled ();
#else
  return 0;
#endif
}

void
__v_gc_collect (void)
{
#ifdef LIBV_WITH_GC
  if (use_gc)
    GC_gcollect ();
#endif
}

void
__v_gc_set_enabled (int on)
{
#ifdef LIBV_WITH_GC
  if (!use_gc)
    return;
  if (on)
    GC_enable ();
  else
    GC_disable ();
#else
  (void) on;
#endif
}

/* The heap size, free bytes, bytes allocated in all, unmapped bytes and
   bytes allocated since the last collection.  */

void
__v_gc_heap_usage (uint64_t out[5])
{
  for (int i = 0; i < 5; i++)
    out[i] = 0;
#ifdef LIBV_WITH_GC
  if (use_gc)
    {
      GC_word heap, free_bytes, unmapped, since, total;
      GC_get_heap_usage_safe (&heap, &free_bytes, &unmapped, &since, &total);
      out[0] = heap;
      out[1] = free_bytes;
      out[2] = total;
      out[3] = unmapped;
      out[4] = since;
    }
#endif
}

/* Memory that the garbage collector scans but never frees, for
   malloc_uncollectable.  */

void *
__v_alloc_uncollectable (v_int size)
{
  if (size <= 0)
    size = 1;
#ifdef LIBV_WITH_GC
  if (use_gc)
    {
      void *p = GC_MALLOC_UNCOLLECTABLE ((size_t) size);
      if (!p)
	__v_panic_cstr ("out of memory");
      return p;
    }
#endif
  return __v_glue_alloc ((size_t) size, 0);
}

/* gc_weak_reference: a cell that holds TARGET, the start of an object of
   the collector, until the collector frees it, or NULL without the
   collector.  */

#ifdef LIBV_WITH_GC
static void *
weak_load (void *cell)
{
  return *(void **) cell;
}
#endif

void *
__v_gc_weak_new (void *target)
{
#ifdef LIBV_WITH_GC
  if (use_gc && !GC_get_find_leak () && GC_base (target) == target)
    {
      void **cell = (void **) GC_MALLOC_ATOMIC (sizeof (void *));
      if (!cell)
	return 0;
      *cell = target;
      if (GC_general_register_disappearing_link (cell, target) != 0)
	return 0;
      return cell;
    }
#endif
  (void) target;
  return 0;
}

void *
__v_gc_weak_get (void *cell)
{
#ifdef LIBV_WITH_GC
  return GC_call_with_alloc_lock (weak_load, cell);
#else
  return *(void **) cell;
#endif
}

/* gc_get_warn_proc and gc_set_warn_proc of the builtin module: the
   function that prints the warnings of the garbage collector, which does
   nothing without one.  */

static void
no_gc_warnings (char *msg, uintptr_t arg)
{
  (void) msg;
  (void) arg;
}

void *
__v_gc_get_warn_proc (void)
{
#ifdef LIBV_WITH_GC
  return (void *) GC_get_warn_proc ();
#else
  return (void *) no_gc_warnings;
#endif
}

void
__v_gc_set_warn_proc (void *cb)
{
#ifdef LIBV_WITH_GC
  GC_set_warn_proc ((GC_warn_proc) cb);
#else
  (void) cb;
  (void) no_gc_warnings;
#endif
}

uint64_t
__v_gc_memory_use (void)
{
#ifdef LIBV_WITH_GC
  if (use_gc)
    return GC_get_memory_use ();
#endif
  return 0;
}

static inline void *
alloc (size_t size, int noscan)
{
#ifdef LIBV_WITH_GC
  if (use_gc)
    {
      if (noscan)
	{
	  void *p = GC_MALLOC_ATOMIC (size);
	  if (p)
	    memset (p, 0, size);
	  return p;
	}
      return GC_MALLOC (size);
    }
#endif
  (void) noscan;
  return calloc (1, size);
}

void *
__v_glue_alloc (size_t size, int noscan)
{
  begin_alloc ();
  void *p = alloc (size, noscan);
  end_alloc ();
  return p;
}

void *
__v_glue_realloc (void *p, size_t old_size, size_t new_size)
{
  void *q;
  (void) old_size;
  begin_alloc ();
#ifdef LIBV_WITH_GC
  if (use_gc)
    q = GC_REALLOC (p, new_size);
  else
#endif
    q = realloc (p, new_size);
  end_alloc ();
  return q;
}

void
__v_glue_free (void *p)
{
  begin_alloc ();
#ifdef LIBV_WITH_GC
  if (use_gc)
    GC_FREE (p);
  else
#endif
    free (p);
  end_alloc ();
}

void
__v_gc_add_roots (void *lo, void *hi)
{
#ifdef LIBV_WITH_GC
  if (use_gc)
    GC_add_roots (lo, hi);
#else
  (void) lo;
  (void) hi;
#endif
}

#ifndef MAP_ANONYMOUS
#define MAP_ANONYMOUS MAP_ANON
#endif

/* The machine code of closures.  The thunks of core.c are written into
   writable memory that then becomes executable; GCC's trampolines, on the
   other processors, need memory that is writable and executable, which
   systems that enforce W^X refuse.  */

void *
__v_glue_alloc_exec (size_t size)
{
  int prot = PROT_READ | PROT_WRITE;
#ifndef V_CLOSURE_THUNKS
  prot |= PROT_EXEC;
#endif
  void *p = mmap (NULL, size, prot, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  return p == MAP_FAILED ? NULL : p;
}

int
__v_glue_protect_exec (void *p, size_t size)
{
  return mprotect (p, size, PROT_READ | PROT_EXEC) == 0 ? 0 : -1;
}
