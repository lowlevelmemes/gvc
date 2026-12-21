/* sync.c -- Interface casts, threads, locks and channels of the V run
   time.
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

/* The thread glue, which a freestanding program may leave out (see
   v-glue.h).  */
#ifdef LIBV_CORE
static void *
g_mutex_new (void)
{
  return __v_glue_mutex_new ? __v_glue_mutex_new () : (void *) 1;
}

static void
g_mutex_lock (void *m)
{
  if (__v_glue_mutex_lock)
    __v_glue_mutex_lock (m);
}

static void
g_mutex_unlock (void *m)
{
  if (__v_glue_mutex_unlock)
    __v_glue_mutex_unlock (m);
}

static void *
g_cond_new (void)
{
  return __v_glue_cond_new ? __v_glue_cond_new () : (void *) 1;
}

static void
g_cond_wait (void *c, void *m)
{
  if (!__v_glue_cond_wait)
    __v_panic_cstr ("deadlock: blocking without the thread glue");
  __v_glue_cond_wait (c, m);
}

static int
g_cond_timedwait (void *c, void *m, int64_t ns)
{
  if (__v_glue_cond_timedwait)
    return __v_glue_cond_timedwait (c, m, ns);
  if (__v_glue_sleep_ns)
    __v_glue_sleep_ns (ns);
  return 1;
}

static void
g_cond_broadcast (void *c)
{
  if (__v_glue_cond_broadcast)
    __v_glue_cond_broadcast (c);
}

static void *
g_thread_create (void (*fn) (void *), void *arg)
{
  if (!__v_glue_thread_create)
    __v_panic_cstr ("spawn needs the __v_glue_thread_create glue function");
  return __v_glue_thread_create (fn, arg);
}

static void
g_thread_join (void *t)
{
  if (__v_glue_thread_join)
    __v_glue_thread_join (t);
}

static int64_t
g_time_ns (void)
{
  return __v_glue_time_ns ? __v_glue_time_ns () : 0;
}
#else
# define g_mutex_new __v_glue_mutex_new
# define g_mutex_lock __v_glue_mutex_lock
# define g_mutex_unlock __v_glue_mutex_unlock
# define g_cond_new __v_glue_cond_new
# define g_cond_wait __v_glue_cond_wait
# define g_cond_timedwait __v_glue_cond_timedwait
# define g_cond_broadcast __v_glue_cond_broadcast
# define g_thread_create __v_glue_thread_create
# define g_thread_join __v_glue_thread_join
# define g_time_ns __v_glue_time_ns
#endif

/* ------------------------------------------------------------------
   Spin locks for short critical sections (no glue needed).  */

static void
spin_lock (volatile int *l)
{
  while (__atomic_exchange_n (l, 1, __ATOMIC_ACQUIRE))
    while (__atomic_load_n (l, __ATOMIC_RELAXED))
      ;
}

static void
spin_unlock (volatile int *l)
{
  __atomic_store_n (l, 0, __ATOMIC_RELEASE);
}

/* ------------------------------------------------------------------
   Interface casts: build a method table for a dynamic type and a target
   interface by name.  */

typedef struct itab_cache
{
  const v_typeinfo *type;
  const v_typeinfo *iface;
  void *itab;
  int visible;			/* The type implements it for any code.  */
  struct itab_cache *next;
} itab_cache;

static itab_cache *itabs;
static volatile int itabs_lock;

/* Whether the signature A is WANT, in which `*' stands for a reference or for
   `mut'.  */

static bool
same_sig (const char *a, const char *want)
{
  if (!want || a == want)
    return true;
  if (!a)
    return false;
  for (; *want; a++, want++)
    if (*want == '*' && *a == 'm' && a[1] == 'u' && a[2] == 't'
	&& a[3] == ' ')
      a += 3;
    else if (*a != (*want == '*' ? '&' : *want))
      return false;
  return !*a;
}

/* Whether an interface of MODULE may be implemented by a method or a field of
   which KNOWN says what modules know of it.  */

static bool
visible (const char *known, const char *module)
{
  if (!known || !module)
    return true;
  size_t n = __builtin_strlen (module);
  for (; *known; known++)
    if (*known == '\n' && __builtin_strncmp (known, module, n) == 0)
      return true;
  return false;
}

/* The method of T that implements the method M of an interface of MODULE, or
   of one that T is known to implement if that is null.  */

static const v_method_entry *
find_method (const v_typeinfo *t, const v_method_entry *m, const char *module)
{
  for (v_int i = 0; i < t->nmethods; i++)
    if (__v_string_eq (t->methods[i].name, m->name))
      {
	const v_method_entry *f = &t->methods[i];
	if (!same_sig (f->sig, m->sig) || !visible (f->known, module)
	    || ((m->flags & V_METHOD_MUT) && !(f->flags & V_METHOD_MUT))
	    || (f->flags & ~m->flags & (V_METHOD_UNSAFE | V_METHOD_CHANGES)))
	  return 0;
	return f;
      }
  return 0;
}

/* The field of T that is the field F of an interface.  */

static const v_field_entry *
find_field (const v_typeinfo *t, const v_field_entry *f, const char *module)
{
  for (v_int i = 0; i < t->nfields; i++)
    if (__v_string_eq (t->fields[i].name, f->name))
      return same_sig (t->fields[i].sig, f->sig)
	     && !(f->flags & ~t->fields[i].flags & V_FIELD_MUT)
	     && visible (t->fields[i].known, module)
	     ? &t->fields[i] : 0;
  return 0;
}

static bool
implements (const v_typeinfo *t, const v_typeinfo *iface, const char *module)
{
  for (v_int i = 0; i < iface->nmethods; i++)
    if (!find_method (t, &iface->methods[i], module))
      return false;
  for (v_int i = 0; i < iface->nfields; i++)
    if (!find_field (t, &iface->fields[i], module))
      return false;
  return true;
}

static void V_NORETURN
panic_iface_cast (const v_typeinfo *t, const v_typeinfo *target)
{
  v_string parts[5] = { V_LIT ("cannot cast `"), t->name,
			V_LIT ("` to interface `"), target->name,
			V_LIT ("`") };
  __v_panic (__v_string_concat_n (5, parts));
}

/* The method table of what SRC holds for the interface TARGET, which it has to
   implement, with what code of MODULE may use if that is not null.  */

static const void *
iface_itab (const v_iface *src, const v_typeinfo *target, const char *module)
{
  if (!src->itab)
    return 0;
  const v_typeinfo *t = *(const v_typeinfo *const *) src->itab;
  spin_lock (&itabs_lock);
  for (itab_cache *c = itabs; c; c = c->next)
    if (c->type == t && c->iface == target)
      {
	spin_unlock (&itabs_lock);
	if (module && !__atomic_load_n (&c->visible, __ATOMIC_RELAXED))
	  {
	    if (!implements (t, target, module))
	      panic_iface_cast (t, target);
	    __atomic_store_n (&c->visible, 1, __ATOMIC_RELAXED);
	  }
	return c->itab;
      }
  spin_unlock (&itabs_lock);
  if (!implements (t, target, module))
    panic_iface_cast (t, target);
  v_int nm = target->nmethods ? target->nmethods : 1;
  v_int nf = target->nfields ? target->nfields : 1;
  void **tab = (void **) __v_alloc ((1 + nm + nf) * (v_int) sizeof (void *));
  tab[0] = (void *) t;
  for (v_int i = 0; i < target->nmethods; i++)
    tab[1 + i] = find_method (t, &target->methods[i], 0)->fn;
  v_int *offs = (v_int *) (tab + 1 + nm);
  for (v_int i = 0; i < target->nfields; i++)
    offs[i] = find_field (t, &target->fields[i], 0)->offset;
  itab_cache *c = (itab_cache *) __v_alloc (sizeof (itab_cache));
  c->type = t;
  c->iface = target;
  c->itab = tab;
  c->visible = module != 0;
  spin_lock (&itabs_lock);
  c->next = itabs;
  itabs = c;
  spin_unlock (&itabs_lock);
  return tab;
}

/* The method table for a cast that the program writes.  */

const void *
__v_iface_cast (const v_iface *src, const v_typeinfo *target)
{
  return iface_itab (src, target, target->module);
}

/* And for a value of an interface that has all that TARGET has, so that the
   cast uses nothing that a module keeps private anew.  */

const void *
__v_iface_convert (const v_iface *src, const v_typeinfo *target)
{
  return iface_itab (src, target, 0);
}

bool
__v_iface_is (const v_iface *src, const v_typeinfo *target)
{
  if (!src->itab)
    return false;
  const v_typeinfo *t = *(const v_typeinfo *const *) src->itab;
  return implements (t, target, target->module);
}

/* ------------------------------------------------------------------
   Threads.  */

typedef struct v_thread
{
  void *handle;
  int state;		/* THREAD_*.  */
} v_thread;

enum
{
  THREAD_RUNNING = 0,
  THREAD_JOINING = 1,
  THREAD_JOINED = 2
};

void *
__v_thread_spawn (void (*fn) (void *), void *ctx)
{
  v_thread *t = (v_thread *) __v_alloc (sizeof (v_thread));
  t->handle = g_thread_create (fn, ctx);
  if (!t->handle)
    __v_panic_cstr ("failed to create a thread");
  return t;
}

/* Call FN for each of the N elements of SIZE bytes at P, to release it.  */

void
__v_drop_elems (void *p, v_int n, v_int size, void (*fn) (void *))
{
  for (v_int i = 0; i < n; i++)
    fn ((char *) p + i * size);
}

/* Release what the interface value at P holds, with the method drop() of its
   type, if it has one.  */

void
__v_drop_iface (void *p)
{
  const v_iface *v = (const v_iface *) p;
  if (!v->object || !v->itab)
    return;
  const v_typeinfo *t = *(const v_typeinfo *const *) v->itab;
  for (v_int i = 0; i < t->nmethods; i++)
    {
      const v_method_entry *m = &t->methods[i];
      if (m->name.len == 4 && !__builtin_memcmp (m->name.str, "drop", 4)
	  && (m->flags & V_METHOD_MUT) && m->sig && m->sig[0] == '('
	  && m->sig[1] == ')'
	  && (!m->sig[2] || __builtin_strcmp (m->sig + 2, "void") == 0))
	((void (*) (void *)) m->fn) (v->object);
    }
}

void
__v_thread_join (void *th)
{
  v_thread *t = (v_thread *) th;
  /* As the official compiler, a handle of no thread is an error.  */
  if (!t)
    __v_panic_cstr ("unable to join thread");
  /* Of the threads that wait for it, one joins it, as the system allows
     it once, and the others wait for that one.  */
  int state = THREAD_RUNNING;
  if (__atomic_compare_exchange_n (&t->state, &state, THREAD_JOINING, false,
				   __ATOMIC_ACQUIRE, __ATOMIC_ACQUIRE))
    {
      g_thread_join (t->handle);
      __atomic_store_n (&t->state, THREAD_JOINED, __ATOMIC_RELEASE);
      return;
    }
  while (__atomic_load_n (&t->state, __ATOMIC_ACQUIRE) != THREAD_JOINED)
    __v_thread_yield ();
}

/* An identifier of the calling thread: the glue's, or 1 in a program
   without threads.  */

uint64_t
__v_thread_id (void)
{
#ifdef LIBV_CORE
  if (!__v_glue_thread_self)
    return 1;
#endif
  return __v_glue_thread_self ();
}

void
__v_thread_yield (void)
{
#ifdef LIBV_CORE
  if (!__v_glue_thread_yield)
    return;
#endif
  __v_glue_thread_yield ();
}

/* ------------------------------------------------------------------
   Read/write mutexes for shared variables.  */

typedef struct v_rwmutex
{
  void *mtx;
  void *cond;
  int readers;
  int writer;
  /* The thread that holds it for writing.  */
  uint64_t owner;
} v_rwmutex;

/* Whether the calling thread holds M, whose lock it holds, for writing:
   waiting for M would never end then.  Without the glue that tells
   threads apart, there is no telling.  */

static bool
own_write_lock (v_rwmutex *m)
{
#ifdef LIBV_CORE
  if (!__v_glue_thread_self)
    return false;
#endif
  return m->writer && m->owner == __v_thread_id ();
}

/* As the official run time does, where pthread_rwlock reports EDEADLK.  */

static void
refuse_own_lock (v_rwmutex *m)
{
  if (own_write_lock (m))
    {
      g_mutex_unlock (m->mtx);
      __v_panic_cstr ("Resource deadlock avoided");
    }
}

void *
__v_mutex_new (void)
{
  v_rwmutex *m = (v_rwmutex *) __v_alloc (sizeof (v_rwmutex));
  m->mtx = g_mutex_new ();
  m->cond = g_cond_new ();
  return m;
}

/* The lock P, of an object that its new_ function made: the zero value of
   its type has none.  */

static v_rwmutex *
rwmutex_of (void *p)
{
  if (!p)
    __v_panic_cstr ("lock of an object that was not initialized");
  return (v_rwmutex *) p;
}

void
__v_mutex_lock (void *p)
{
  v_rwmutex *m = rwmutex_of (p);
  g_mutex_lock (m->mtx);
  refuse_own_lock (m);
  while (m->writer || m->readers)
    g_cond_wait (m->cond, m->mtx);
  m->writer = 1;
  m->owner = __v_thread_id ();
  g_mutex_unlock (m->mtx);
}

void
__v_mutex_unlock (void *p)
{
  v_rwmutex *m = rwmutex_of (p);
  g_mutex_lock (m->mtx);
  m->writer = 0;
  m->owner = 0;
  g_cond_broadcast (m->cond);
  g_mutex_unlock (m->mtx);
}

void
__v_mutex_rlock (void *p)
{
  v_rwmutex *m = rwmutex_of (p);
  g_mutex_lock (m->mtx);
  refuse_own_lock (m);
  while (m->writer)
    g_cond_wait (m->cond, m->mtx);
  m->readers++;
  g_mutex_unlock (m->mtx);
}

void
__v_mutex_runlock (void *p)
{
  v_rwmutex *m = (v_rwmutex *) p;
  g_mutex_lock (m->mtx);
  m->readers--;
  if (m->readers == 0)
    g_cond_broadcast (m->cond);
  g_mutex_unlock (m->mtx);
}

/* Release the write lock, or a read lock if the mutex is not locked for
   writing, as pthread_rwlock_unlock does (RwMutex.unlock).  */

void
__v_mutex_unlock_any (void *p)
{
  v_rwmutex *m = (v_rwmutex *) p;
  g_mutex_lock (m->mtx);
  if (m->writer)
    {
      m->writer = 0;
      m->owner = 0;
    }
  else if (m->readers > 0)
    m->readers--;
  if (!m->writer && m->readers == 0)
    g_cond_broadcast (m->cond);
  g_mutex_unlock (m->mtx);
}

/* Lock the N mutexes MTXS of a lock statement, for reading where READS
   has it, in the order of their addresses, so that statements that lock
   the same objects in other orders cannot deadlock, as with the official
   V compiler.  A mutex that several objects share, as objects that alias
   the same shared value do, is locked once, for writing if any of them
   is; its other entries become null, which __v_mutex_unlock_many skips.  */

void
__v_mutex_lock_many (v_int n, void **mtxs, int *reads)
{
  for (v_int i = 1; i < n; i++)
    for (v_int j = i;
	 j > 0 && (uintptr_t) mtxs[j - 1] > (uintptr_t) mtxs[j]; j--)
      {
	void *t = mtxs[j];
	mtxs[j] = mtxs[j - 1];
	mtxs[j - 1] = t;
	int r = reads[j];
	reads[j] = reads[j - 1];
	reads[j - 1] = r;
      }
  for (v_int i = 1, k = 0; i < n; i++)
    if (mtxs[i] == mtxs[k])
      {
	reads[k] = reads[k] && reads[i];
	mtxs[i] = NULL;
      }
    else
      k = i;
  for (v_int i = 0; i < n; i++)
    {
      if (!mtxs[i])
	continue;
      if (reads[i])
	__v_mutex_rlock (mtxs[i]);
      else
	__v_mutex_lock (mtxs[i]);
    }
}

/* Unlock what __v_mutex_lock_many locked, with the arrays it left.  */

void
__v_mutex_unlock_many (v_int n, void **mtxs, int *reads)
{
  for (v_int i = n; i-- > 0;)
    {
      if (!mtxs[i])
	continue;
      if (reads[i])
	__v_mutex_runlock (mtxs[i]);
      else
	__v_mutex_unlock (mtxs[i]);
    }
}

/* ------------------------------------------------------------------
   Channels.  All channels share one lock and one condition variable:
   simple, and enough for select over any set of channels.  */

typedef struct v_chan
{
  v_int esize;
  v_int cap;		/* 0 for unbuffered channels.  */
  v_int head;
  v_int count;
  uint8_t *buf;		/* max (cap, 1) elements.  */
  bool closed;
  void *close_err;	/* The IError of close(err), or null.  */
  /* Unbuffered hand-over state.  */
  v_int taken;		/* Number of values taken by receivers.  */
  v_int pushed;		/* Number of values pushed.  */
  v_int receivers;	/* Number of receivers waiting for a value.  */
} v_chan;

enum
{
  CHAN_SUCCESS = 0,
  CHAN_NOT_READY = 1,
  CHAN_CLOSED = 2
};

static void *chan_mtx;
static void *chan_cond;
static volatile int chan_init_lock;

static void
chan_global_init (void)
{
  if (__atomic_load_n (&chan_mtx, __ATOMIC_ACQUIRE))
    return;
  spin_lock (&chan_init_lock);
  if (!chan_mtx)
    {
      chan_cond = g_cond_new ();
      __atomic_store_n (&chan_mtx, g_mutex_new (), __ATOMIC_RELEASE);
    }
  spin_unlock (&chan_init_lock);
}

void *
__v_chan_new (v_int esize, v_int cap)
{
  chan_global_init ();
  v_chan *c = (v_chan *) __v_alloc (sizeof (v_chan));
  c->esize = esize;
  c->cap = cap < 0 ? 0 : cap;
  c->buf = (uint8_t *) __v_alloc (__v_size (c->cap ? c->cap : 1,
					    esize ? esize : 1));
  return c;
}

/* The channel P, which is null where the zero value of its type is: that of
   a key that a map does not have, say.  */

static v_chan *
chan_of (void *p)
{
  if (V_UNLIKELY (!p))
    __v_panic_cstr ("use of a channel that was not made with chan T{}");
  return (v_chan *) p;
}

static v_int
slots (const v_chan *c)
{
  return c->cap ? c->cap : 1;
}

/* With the global lock held.  */

static bool
can_push (const v_chan *c)
{
  return c->count < slots (c);
}

/* Whether a push that must not wait can complete: an unbuffered channel
   takes a value only when a receiver is waiting for it.  */

static bool
push_ready (const v_chan *c)
{
  if (c->cap)
    return c->count < c->cap;
  return c->count == 0 && c->receivers > 0;
}

static void
do_push (v_chan *c, const void *elem)
{
  v_int pos = (c->head + c->count) % slots (c);
  if (c->esize)
    __builtin_memcpy (c->buf + pos * c->esize, elem, (size_t) c->esize);
  c->count++;
  c->pushed++;
}

static void
do_pop (v_chan *c, void *out)
{
  if (c->esize)
    __builtin_memcpy (out, c->buf + c->head * c->esize, (size_t) c->esize);
  c->head = (c->head + 1) % slots (c);
  c->count--;
  c->taken++;
}

int
__v_chan_push (void *p, const void *elem)
{
  v_chan *c = chan_of (p);
  g_mutex_lock (chan_mtx);
  while (!c->closed && !can_push (c))
    g_cond_wait (chan_cond, chan_mtx);
  if (c->closed)
    {
      g_mutex_unlock (chan_mtx);
      return CHAN_CLOSED;
    }
  do_push (c, elem);
  v_int my = c->pushed;
  g_cond_broadcast (chan_cond);
  if (c->cap == 0)
    {
      /* Unbuffered: wait until a receiver took the value.  */
      while (c->taken < my && !c->closed)
	g_cond_wait (chan_cond, chan_mtx);
    }
  g_mutex_unlock (chan_mtx);
  return CHAN_SUCCESS;
}

int
__v_chan_pop (void *p, void *out)
{
  v_chan *c = chan_of (p);
  g_mutex_lock (chan_mtx);
  if (c->count == 0 && !c->closed)
    {
      /* Let pushes that must not wait see this receiver.  */
      c->receivers++;
      g_cond_broadcast (chan_cond);
      while (c->count == 0 && !c->closed)
	g_cond_wait (chan_cond, chan_mtx);
      c->receivers--;
    }
  if (c->count == 0)
    {
      g_mutex_unlock (chan_mtx);
      return CHAN_CLOSED;
    }
  do_pop (c, out);
  g_cond_broadcast (chan_cond);
  g_mutex_unlock (chan_mtx);
  return CHAN_SUCCESS;
}

int
__v_chan_try_push (void *p, const void *elem)
{
  v_chan *c = chan_of (p);
  int r;
  g_mutex_lock (chan_mtx);
  if (c->closed)
    r = CHAN_CLOSED;
  else if (!push_ready (c))
    r = CHAN_NOT_READY;
  else
    {
      do_push (c, elem);
      g_cond_broadcast (chan_cond);
      r = CHAN_SUCCESS;
    }
  g_mutex_unlock (chan_mtx);
  return r;
}

int
__v_chan_try_pop (void *p, void *out)
{
  v_chan *c = chan_of (p);
  int r;
  g_mutex_lock (chan_mtx);
  if (c->count > 0)
    {
      do_pop (c, out);
      g_cond_broadcast (chan_cond);
      r = CHAN_SUCCESS;
    }
  else
    r = c->closed ? CHAN_CLOSED : CHAN_NOT_READY;
  g_mutex_unlock (chan_mtx);
  return r;
}

/* A receive without `or {}' from a closed channel of references, functions or
   interfaces, or of what holds them, would give null ones.  */

void
__v_chan_closed_ref (void)
{
  __v_panic_cstr ("receive from a closed channel, whose values have "
		  "references: handle it with or {}");
}

void
__v_chan_close (void *p)
{
  v_chan *c = chan_of (p);
  g_mutex_lock (chan_mtx);
  c->closed = true;
  g_cond_broadcast (chan_cond);
  g_mutex_unlock (chan_mtx);
}

/* ch.close(err): closes the channel with the IError at ERR, of SIZE
   bytes, which its receivers get.  */

void
__v_chan_close_err (void *p, const void *err, v_int size)
{
  v_chan *c = chan_of (p);
  void *copy = __v_alloc (size);
  __builtin_memcpy (copy, err, (size_t) size);
  g_mutex_lock (chan_mtx);
  c->close_err = copy;
  c->closed = true;
  g_cond_broadcast (chan_cond);
  g_mutex_unlock (chan_mtx);
}

/* The IError that the channel was closed with, or null.  */

void *
__v_chan_err (void *p)
{
  v_chan *c = chan_of (p);
  g_mutex_lock (chan_mtx);
  void *e = c->close_err;
  g_mutex_unlock (chan_mtx);
  return e;
}

v_int
__v_chan_len (void *p)
{
  v_chan *c = (v_chan *) p;
  if (!c)
    return 0;
  g_mutex_lock (chan_mtx);
  v_int n = c->cap ? c->count : 0;
  g_mutex_unlock (chan_mtx);
  return n;
}

v_int
__v_chan_cap (void *p)
{
  return p ? ((v_chan *) p)->cap : 0;
}

bool
__v_chan_closed (void *p)
{
  v_chan *c = (v_chan *) p;
  if (!c)
    return false;
  g_mutex_lock (chan_mtx);
  bool r = c->closed;
  g_mutex_unlock (chan_mtx);
  return r;
}

/* The modes of select, which differ in what they do with channels that
   are closed:

     SELECT_CLOSED  (select expressions and sync.channel_select) A closed
		    channel that cannot pop a value counts as closed.
     SELECT_READY   (select statements) Popping from a closed channel
		    succeeds with a zero value, like a receive does.
     SELECT_SKIP    (select with else, or a negative timeout) A closed
		    channel counts as closed, even with values left.

   A pop whose IS_PUSH is SELECT_POP_REF is of values that hold references,
   functions or interfaces, for which there is no zero value: it panics
   where it would give one.

   With the global lock held, return the index of the operation done, -2
   when all channels are closed, and -1 when none is ready.  */

enum
{
  SELECT_CLOSED = 0,
  SELECT_READY = 1,
  SELECT_SKIP = 2
};

enum
{
  SELECT_POP = 0,
  SELECT_PUSH = 1,
  SELECT_POP_REF = 2
};

static v_int
select_scan (v_int n, void **chans, const int *is_push, void **ptrs,
	     int mode)
{
  v_int nclosed = 0, ready_closed = -1;
  for (v_int i = 0; i < n; i++)
    {
      v_chan *c = (v_chan *) chans[i];
      if (is_push[i] == SELECT_PUSH)
	{
	  if (c->closed)
	    nclosed++;
	  else if (push_ready (c))
	    {
	      do_push (c, ptrs[i]);
	      return i;
	    }
	}
      else if (c->closed && (mode == SELECT_SKIP || c->count == 0))
	{
	  nclosed++;
	  if (mode == SELECT_READY && ready_closed < 0)
	    ready_closed = i;
	}
      else if (c->count > 0)
	{
	  do_pop (c, ptrs[i]);
	  return i;
	}
    }
  if (ready_closed >= 0)
    {
      v_chan *c = (v_chan *) chans[ready_closed];
      if (is_push[ready_closed] == SELECT_POP_REF)
	{
	  g_mutex_unlock (chan_mtx);
	  __v_chan_closed_ref ();
	}
      if (c->esize)
	__builtin_memset (ptrs[ready_closed], 0, (size_t) c->esize);
      return ready_closed;
    }
  /* A select of no channels waits for its timeout, or takes its else,
     as with the official V compiler.  */
  return n > 0 && nclosed == n ? -2 : -1;
}

/* While a select waits, its pops count as receivers of their channels.  */

static void
select_receivers (v_int n, void **chans, const int *is_push, v_int delta)
{
  for (v_int i = 0; i < n; i++)
    if (is_push[i] != SELECT_PUSH)
      ((v_chan *) chans[i])->receivers += delta;
}

/* Wait until one of the N operations can be done, and do it: CHANS[I]
   pushes the value at PTRS[I] if IS_PUSH[I], and pops a value into it
   otherwise.  TIMEOUT_NS is INT64_MAX to wait without a time limit, and 0
   or less not to wait; a negative TIMEOUT_NS selects SELECT_SKIP.  Return
   the index of the operation done, -1 on timeout, and -2 when all
   channels are closed (also when N is 0).  */

v_int
__v_chan_select_mode (v_int n, void **chans, int *is_push, void **ptrs,
		      int64_t timeout_ns, int mode)
{
  chan_global_init ();
  for (v_int i = 0; i < n; i++)
    (void) chan_of (chans[i]);
  if (timeout_ns < 0)
    {
      mode = SELECT_SKIP;
      timeout_ns = 0;
    }
  bool forever = timeout_ns == INT64_MAX;
  int64_t deadline = timeout_ns > 0 && !forever ? g_time_ns () + timeout_ns
						 : 0;
  bool waiting = false;
  v_int r;
  g_mutex_lock (chan_mtx);
  for (;;)
    {
      r = select_scan (n, chans, is_push, ptrs, mode);
      if (r != -1 || timeout_ns == 0)
	break;
      if (!waiting)
	{
	  select_receivers (n, chans, is_push, 1);
	  waiting = true;
	  g_cond_broadcast (chan_cond);
	}
      if (forever)
	g_cond_wait (chan_cond, chan_mtx);
      else
	{
	  int64_t now = g_time_ns ();
	  if (now >= deadline)
	    break;
	  g_cond_timedwait (chan_cond, chan_mtx, deadline - now);
	}
    }
  if (waiting)
    select_receivers (n, chans, is_push, -1);
  if (r >= 0)
    g_cond_broadcast (chan_cond);
  g_mutex_unlock (chan_mtx);
  return r;
}

/* ------------------------------------------------------------------
   The sync module.  Its objects are created on first use, in a pointer
   slot of the V struct, so that zero initialized V structs work.  */

static void *
lazy_object (void **slot, void *(*make) (void))
{
  void *p = __atomic_load_n (slot, __ATOMIC_ACQUIRE);
  if (p)
    return p;
  void *n = make ();
  void *expected = NULL;
  if (__atomic_compare_exchange_n (slot, &expected, n, false,
				   __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
    return n;
  /* Another thread was first.  The glue cannot destroy N: leak it.  */
  return expected;
}

void *
__v_sync_rwmutex (void **slot)
{
  return lazy_object (slot, __v_mutex_new);
}

bool
__v_mutex_trylock (void *p)
{
  v_rwmutex *m = (v_rwmutex *) p;
  bool ok = false;
  g_mutex_lock (m->mtx);
  if (!m->writer && !m->readers)
    {
      m->writer = 1;
      m->owner = __v_thread_id ();
      ok = true;
    }
  g_mutex_unlock (m->mtx);
  return ok;
}

bool
__v_mutex_tryrlock (void *p)
{
  v_rwmutex *m = (v_rwmutex *) p;
  bool ok = false;
  g_mutex_lock (m->mtx);
  if (!m->writer)
    {
      m->readers++;
      ok = true;
    }
  g_mutex_unlock (m->mtx);
  return ok;
}

/* A counter with a lock and a condition variable, for semaphores and wait
   groups.  */

typedef struct v_counter
{
  void *mtx;
  void *cond;
  int64_t count;
} v_counter;

static void *
counter_new (void)
{
  v_counter *c = (v_counter *) __v_alloc (sizeof (v_counter));
  c->mtx = g_mutex_new ();
  c->cond = g_cond_new ();
  return c;
}

void *
__v_sync_counter (void **slot)
{
  return lazy_object (slot, counter_new);
}

void
__v_sem_init (void *p, int64_t n)
{
  v_counter *c = (v_counter *) p;
  g_mutex_lock (c->mtx);
  c->count = n;
  g_cond_broadcast (c->cond);
  g_mutex_unlock (c->mtx);
}

void
__v_sem_post (void *p)
{
  v_counter *c = (v_counter *) p;
  g_mutex_lock (c->mtx);
  c->count++;
  g_cond_broadcast (c->cond);
  g_mutex_unlock (c->mtx);
}

void
__v_sem_wait (void *p)
{
  v_counter *c = (v_counter *) p;
  g_mutex_lock (c->mtx);
  while (c->count <= 0)
    g_cond_wait (c->cond, c->mtx);
  c->count--;
  g_mutex_unlock (c->mtx);
}

bool
__v_sem_try_wait (void *p)
{
  v_counter *c = (v_counter *) p;
  bool ok = false;
  g_mutex_lock (c->mtx);
  if (c->count > 0)
    {
      c->count--;
      ok = true;
    }
  g_mutex_unlock (c->mtx);
  return ok;
}

bool
__v_sem_timed_wait (void *p, int64_t timeout_ns)
{
  v_counter *c = (v_counter *) p;
  int64_t deadline = g_time_ns () + timeout_ns;
  bool ok = true;
  g_mutex_lock (c->mtx);
  while (c->count <= 0)
    {
      int64_t left = deadline - g_time_ns ();
      if (left <= 0)
	{
	  ok = false;
	  break;
	}
      g_cond_timedwait (c->cond, c->mtx, left);
    }
  if (ok)
    c->count--;
  g_mutex_unlock (c->mtx);
  return ok;
}

void
__v_wg_add (void *p, int64_t delta)
{
  v_counter *c = (v_counter *) p;
  g_mutex_lock (c->mtx);
  c->count += delta;
  int64_t n = c->count;
  if (n <= 0)
    g_cond_broadcast (c->cond);
  g_mutex_unlock (c->mtx);
  if (n < 0)
    __v_panic_cstr ("sync.WaitGroup: negative counter");
}

void
__v_wg_wait (void *p)
{
  v_counter *c = (v_counter *) p;
  g_mutex_lock (c->mtx);
  while (c->count > 0)
    g_cond_wait (c->cond, c->mtx);
  g_mutex_unlock (c->mtx);
}

/* ------------------------------------------------------------------
   Thread-local storage for the sync module.  Each function returns 0 on
   success.  The glue provides it with the keys of the system; without
   that glue, a list of (key, thread, value) entries does.  */

#ifdef LIBV_CORE
typedef struct tls_entry
{
  uint64_t key;
  uint64_t thread;
  void *value;
  struct tls_entry *next;
} tls_entry;

static tls_entry *tls_entries;
static uint64_t tls_last_key;
static volatile int tls_lock;
#endif

v_int
__v_tls_create (uint64_t *key)
{
#ifdef LIBV_CORE
  if (!__v_glue_tls_create)
    {
      spin_lock (&tls_lock);
      *key = ++tls_last_key;
      spin_unlock (&tls_lock);
      return 0;
    }
#endif
  return __v_glue_tls_create (key);
}

v_int
__v_tls_delete (uint64_t key)
{
#ifdef LIBV_CORE
  if (!__v_glue_tls_delete)
    {
      spin_lock (&tls_lock);
      for (tls_entry **p = &tls_entries; *p;)
	if ((*p)->key == key)
	  *p = (*p)->next;
	else
	  p = &(*p)->next;
      spin_unlock (&tls_lock);
      return 0;
    }
#endif
  return __v_glue_tls_delete (key);
}

v_int
__v_tls_set (uint64_t key, void *value)
{
#ifdef LIBV_CORE
  if (!__v_glue_tls_set)
    {
      uint64_t self = __v_thread_id ();
      tls_entry *n = 0;
      for (;;)
	{
	  spin_lock (&tls_lock);
	  tls_entry *e = tls_entries;
	  while (e && (e->key != key || e->thread != self))
	    e = e->next;
	  if (!e && n)
	    {
	      n->next = tls_entries;
	      tls_entries = e = n;
	    }
	  if (e)
	    {
	      e->value = value;
	      spin_unlock (&tls_lock);
	      return 0;
	    }
	  spin_unlock (&tls_lock);
	  /* Allocate outside the lock, then look again.  */
	  n = (tls_entry *) __v_alloc (sizeof (tls_entry));
	  n->key = key;
	  n->thread = self;
	}
    }
#endif
  return __v_glue_tls_set (key, value);
}

void *
__v_tls_get (uint64_t key)
{
#ifdef LIBV_CORE
  if (!__v_glue_tls_get)
    {
      uint64_t self = __v_thread_id ();
      void *v = 0;
      spin_lock (&tls_lock);
      for (tls_entry *e = tls_entries; e; e = e->next)
	if (e->key == key && e->thread == self)
	  {
	    v = e->value;
	    break;
	  }
      spin_unlock (&tls_lock);
      return v;
    }
#endif
  return __v_glue_tls_get (key);
}
