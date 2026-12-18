/* v-glue.h -- Glue between the V run time and its environment.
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

/* The V run time talks to its environment only through the functions
   declared here.  A hosted libv implements them with the C library and
   POSIX threads (glue-*.c).  A freestanding program (compiled with
   -ffreestanding and linked against a freestanding libv, or against the
   core of a hosted one) provides its own definitions.  Only the groups of
   functions a program actually uses need to be defined:

     Memory      every program that allocates (strings, arrays, maps...).
     Output      print, println, panic, assert.
     Exit        exit, panic, failed asserts.
     Executable memory  closures that capture variables.
     Threads     spawn, channels, shared variables, the sync module.
     Time        select with a timeout, the time module.

   The C compiler builtins memcpy, memmove, memset and memcmp must also be
   available, as GCC requires of every freestanding environment.  */

#ifndef LIBV_V_GLUE_H
#define LIBV_V_GLUE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* In libvcore, the run time for freestanding programs, the optional glue
   functions are weak: a program need not define the groups it does not
   use.  Without the thread glue, a program is single threaded: locks do
   nothing, and blocking on a channel panics.  */
#ifdef LIBV_CORE
# define V_GLUE_OPTIONAL __attribute__ ((__weak__))
#else
# define V_GLUE_OPTIONAL
#endif

/* Memory.  __v_glue_alloc returns zeroed memory; NOSCAN is a hint that
   the block never contains pointers (for garbage collectors).  */
void *__v_glue_alloc (size_t size, int noscan);
void *__v_glue_realloc (void *p, size_t old_size, size_t new_size);
void __v_glue_free (void *p);

/* Memory for the machine code of closures: writable memory that
   __v_glue_protect_exec then makes executable, or without it memory that
   is writable and executable.  */
void *__v_glue_alloc_exec (size_t size) V_GLUE_OPTIONAL;

/* Makes the SIZE bytes at P, in memory from __v_glue_alloc_exec that the
   run time has filled with machine code, executable and read-only.
   Returns 0, or -1 when it cannot.  */
int __v_glue_protect_exec (void *p, size_t size) V_GLUE_OPTIONAL;

/* Output: FD is 1 for standard output and 2 for standard error.  */
void __v_glue_write (int fd, const void *buf, size_t len);

/* Input, for os.input and friends: returns the number of bytes read, 0 at
   end of input and a negative value on errors.  */
long __v_glue_read (int fd, void *buf, size_t len) V_GLUE_OPTIONAL;

/* Program termination.  */
void __v_glue_exit (int code) __attribute__ ((__noreturn__));

/* Threads.  */
void *__v_glue_thread_create (void (*fn) (void *), void *arg) V_GLUE_OPTIONAL;
void __v_glue_thread_join (void *thread) V_GLUE_OPTIONAL;
void __v_glue_thread_yield (void) V_GLUE_OPTIONAL;
/* An identifier of the calling thread, unique among running threads.  */
uint64_t __v_glue_thread_self (void) V_GLUE_OPTIONAL;

/* Thread-local storage, for the sync module: each function returns 0 on
   success.  Without them, the core keeps the values in a list.  */
int __v_glue_tls_create (uint64_t *key) V_GLUE_OPTIONAL;
int __v_glue_tls_delete (uint64_t key) V_GLUE_OPTIONAL;
int __v_glue_tls_set (uint64_t key, void *value) V_GLUE_OPTIONAL;
void *__v_glue_tls_get (uint64_t key) V_GLUE_OPTIONAL;

/* Mutexes and condition variables.  */
void *__v_glue_mutex_new (void) V_GLUE_OPTIONAL;
void __v_glue_mutex_lock (void *mutex) V_GLUE_OPTIONAL;
void __v_glue_mutex_unlock (void *mutex) V_GLUE_OPTIONAL;
void *__v_glue_cond_new (void) V_GLUE_OPTIONAL;
void __v_glue_cond_wait (void *cond, void *mutex) V_GLUE_OPTIONAL;
/* Returns nonzero on timeout.  */
int __v_glue_cond_timedwait (void *cond, void *mutex, int64_t timeout_ns) V_GLUE_OPTIONAL;
void __v_glue_cond_broadcast (void *cond) V_GLUE_OPTIONAL;

/* Monotonic time in nanoseconds, and wall clock time in nanoseconds since
   the Unix epoch.  */
int64_t __v_glue_time_ns (void) V_GLUE_OPTIONAL;
int64_t __v_glue_wall_time_ns (void) V_GLUE_OPTIONAL;
void __v_glue_sleep_ns (int64_t ns) V_GLUE_OPTIONAL;

/* Optional: the offset of local time from UTC at UNIX_SECONDS, in
   seconds.  The default (a weak definition in the core) is 0: local time
   is UTC.  */
int __v_glue_utc_offset (int64_t unix_seconds);

#ifdef __cplusplus
}
#endif

#endif /* LIBV_V_GLUE_H */
