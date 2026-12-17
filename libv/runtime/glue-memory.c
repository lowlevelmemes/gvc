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
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#ifdef LIBV_WITH_GC
#define GC_THREADS 1
#include <gc/gc.h>
#endif

/* 0: use the garbage collector, 1: plain malloc.  */
static int use_gc;

void
__v_gc_init (int gc_mode)
{
#ifdef LIBV_WITH_GC
  if (gc_mode == 0)
    {
      GC_INIT ();
      GC_allow_register_threads ();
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

uint64_t
__v_gc_memory_use (void)
{
#ifdef LIBV_WITH_GC
  if (use_gc)
    return GC_get_memory_use ();
#endif
  return 0;
}

void *
__v_glue_alloc (size_t size, int noscan)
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
__v_glue_realloc (void *p, size_t old_size, size_t new_size)
{
  (void) old_size;
#ifdef LIBV_WITH_GC
  if (use_gc)
    return GC_REALLOC (p, new_size);
#endif
  return realloc (p, new_size);
}

void
__v_glue_free (void *p)
{
#ifdef LIBV_WITH_GC
  if (use_gc)
    {
      GC_FREE (p);
      return;
    }
#endif
  free (p);
}

void *
__v_glue_alloc_exec (size_t size)
{
  void *p = mmap (NULL, size, PROT_READ | PROT_WRITE | PROT_EXEC,
		  MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  return p == MAP_FAILED ? NULL : p;
}
