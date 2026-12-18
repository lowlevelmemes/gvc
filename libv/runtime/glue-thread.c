/* glue-thread.c -- Hosted thread glue of the V run time (POSIX threads).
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
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#include <time.h>
#include <errno.h>

#ifdef LIBV_WITH_GC
#define GC_THREADS 1
#include <gc/gc.h>
#endif

int __v_glue_gc_enabled (void);

typedef struct
{
  void (*fn) (void *);
  void *arg;
} start_info;

static void *
thread_start (void *p)
{
  start_info si = *(start_info *) p;
  free (p);
  si.fn (si.arg);
  return NULL;
}

void *
__v_glue_thread_create (void (*fn) (void *), void *arg)
{
  pthread_t *t = (pthread_t *) malloc (sizeof (pthread_t));
  start_info *si = (start_info *) malloc (sizeof (start_info));
  if (!t || !si)
    return NULL;
  si->fn = fn;
  si->arg = arg;
  int r;
#ifdef LIBV_WITH_GC
  if (__v_glue_gc_enabled ())
    r = GC_pthread_create (t, NULL, thread_start, si);
  else
#endif
    r = pthread_create (t, NULL, thread_start, si);
  if (r != 0)
    {
      free (t);
      free (si);
      return NULL;
    }
  return t;
}

void
__v_glue_thread_join (void *thread)
{
  pthread_t *t = (pthread_t *) thread;
#ifdef LIBV_WITH_GC
  if (__v_glue_gc_enabled ())
    GC_pthread_join (*t, NULL);
  else
#endif
    pthread_join (*t, NULL);
  free (t);
}

void
__v_glue_thread_yield (void)
{
  sched_yield ();
}

uint64_t
__v_glue_thread_self (void)
{
  return (uint64_t) (uintptr_t) pthread_self ();
}

int
__v_glue_tls_create (uint64_t *key)
{
  pthread_key_t k;
  if (pthread_key_create (&k, NULL) != 0)
    return -1;
  *key = (uint64_t) k;
  return 0;
}

int
__v_glue_tls_delete (uint64_t key)
{
  return pthread_key_delete ((pthread_key_t) key) == 0 ? 0 : -1;
}

int
__v_glue_tls_set (uint64_t key, void *value)
{
  return pthread_setspecific ((pthread_key_t) key, value) == 0 ? 0 : -1;
}

void *
__v_glue_tls_get (uint64_t key)
{
  return pthread_getspecific ((pthread_key_t) key);
}

void *
__v_glue_mutex_new (void)
{
  pthread_mutex_t *m = (pthread_mutex_t *) malloc (sizeof *m);
  pthread_mutex_init (m, NULL);
  return m;
}

void
__v_glue_mutex_lock (void *m)
{
  pthread_mutex_lock ((pthread_mutex_t *) m);
}

void
__v_glue_mutex_unlock (void *m)
{
  pthread_mutex_unlock ((pthread_mutex_t *) m);
}

/* Timed waits measure the monotonic clock, which a change of the time of
   day does not move.  Darwin has no clock attribute for condition
   variables, but waits that are given a relative time.  */

void *
__v_glue_cond_new (void)
{
  pthread_cond_t *c = (pthread_cond_t *) malloc (sizeof *c);
  pthread_condattr_t a;
  pthread_condattr_init (&a);
#ifndef __APPLE__
  pthread_condattr_setclock (&a, CLOCK_MONOTONIC);
#endif
  pthread_cond_init (c, &a);
  pthread_condattr_destroy (&a);
  return c;
}

void
__v_glue_cond_wait (void *c, void *m)
{
  pthread_cond_wait ((pthread_cond_t *) c, (pthread_mutex_t *) m);
}

int
__v_glue_cond_timedwait (void *c, void *m, int64_t timeout_ns)
{
  struct timespec ts;
#ifdef __APPLE__
  ts.tv_sec = (time_t) (timeout_ns / 1000000000);
  ts.tv_nsec = (long) (timeout_ns % 1000000000);
  int r = pthread_cond_timedwait_relative_np ((pthread_cond_t *) c,
					      (pthread_mutex_t *) m, &ts);
#else
  clock_gettime (CLOCK_MONOTONIC, &ts);
  int64_t ns = (int64_t) ts.tv_nsec + timeout_ns;
  ts.tv_sec += (time_t) (ns / 1000000000);
  ts.tv_nsec = (long) (ns % 1000000000);
  int r = pthread_cond_timedwait ((pthread_cond_t *) c,
				  (pthread_mutex_t *) m, &ts);
#endif
  return r == ETIMEDOUT;
}

void
__v_glue_cond_broadcast (void *c)
{
  pthread_cond_broadcast ((pthread_cond_t *) c);
}
