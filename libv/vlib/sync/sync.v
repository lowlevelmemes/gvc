// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
//
// Module sync provides synchronization primitives: mutexes, read/write
// mutexes, semaphores, wait groups and once.  The zero value of each is
// ready to use; init() is accepted for compatibility.
module sync

import time

fn C.__v_sync_rwmutex(slot &voidptr) voidptr
fn C.__v_mutex_lock(m voidptr)
fn C.__v_mutex_unlock(m voidptr)
fn C.__v_mutex_rlock(m voidptr)
fn C.__v_mutex_runlock(m voidptr)
fn C.__v_mutex_trylock(m voidptr) bool
fn C.__v_mutex_tryrlock(m voidptr) bool
fn C.__v_sync_counter(slot &voidptr) voidptr
fn C.__v_sem_init(c voidptr, n i64)
fn C.__v_sem_post(c voidptr)
fn C.__v_sem_wait(c voidptr)
fn C.__v_sem_try_wait(c voidptr) bool
fn C.__v_sem_timed_wait(c voidptr, timeout_ns i64) bool
fn C.__v_wg_add(c voidptr, delta i64)
fn C.__v_wg_wait(c voidptr)
fn C.atomic_load_u32(p voidptr) u32
fn C.atomic_store_u32(p voidptr, v u32)

// Mutex is a mutual exclusion lock.
pub struct Mutex {
mut:
	h voidptr
}

// new_mutex returns a new Mutex.
pub fn new_mutex() &Mutex {
	return &Mutex{}
}

// init initializes the mutex (optional).
pub fn (mut m Mutex) init() {
	C.__v_sync_rwmutex(&m.h)
}

// lock locks the mutex, waiting until it is available.
pub fn (mut m Mutex) lock() {
	C.__v_mutex_lock(C.__v_sync_rwmutex(&m.h))
}

// unlock unlocks the mutex.
pub fn (mut m Mutex) unlock() {
	C.__v_mutex_unlock(C.__v_sync_rwmutex(&m.h))
}

// try_lock locks the mutex if it is available, and reports whether it did.
pub fn (mut m Mutex) try_lock() bool {
	return C.__v_mutex_trylock(C.__v_sync_rwmutex(&m.h))
}

// destroy releases the resources of the mutex.
pub fn (mut m Mutex) destroy() {
}

// RwMutex is a lock that can be held by many readers or one writer.
pub struct RwMutex {
mut:
	h voidptr
}

// new_rwmutex returns a new RwMutex.
pub fn new_rwmutex() &RwMutex {
	return &RwMutex{}
}

// init initializes the mutex (optional).
pub fn (mut m RwMutex) init() {
	C.__v_sync_rwmutex(&m.h)
}

// rlock locks the mutex for reading.
pub fn (mut m RwMutex) rlock() {
	C.__v_mutex_rlock(C.__v_sync_rwmutex(&m.h))
}

// runlock releases a read lock.
pub fn (mut m RwMutex) runlock() {
	C.__v_mutex_runlock(C.__v_sync_rwmutex(&m.h))
}

// lock locks the mutex for writing.
pub fn (mut m RwMutex) lock() {
	C.__v_mutex_lock(C.__v_sync_rwmutex(&m.h))
}

// unlock releases the write lock.
pub fn (mut m RwMutex) unlock() {
	C.__v_mutex_unlock(C.__v_sync_rwmutex(&m.h))
}

// try_rlock takes a read lock if possible, and reports whether it did.
pub fn (mut m RwMutex) try_rlock() bool {
	return C.__v_mutex_tryrlock(C.__v_sync_rwmutex(&m.h))
}

// try_wlock takes the write lock if possible, and reports whether it did.
pub fn (mut m RwMutex) try_wlock() bool {
	return C.__v_mutex_trylock(C.__v_sync_rwmutex(&m.h))
}

// destroy releases the resources of the mutex.
pub fn (mut m RwMutex) destroy() {
}

// Semaphore is a counting semaphore.
pub struct Semaphore {
mut:
	h voidptr
}

// new_semaphore returns a new semaphore with a count of 0.
pub fn new_semaphore() &Semaphore {
	return new_semaphore_init(0)
}

// new_semaphore_init returns a new semaphore with a count of `n`.
pub fn new_semaphore_init(n u32) &Semaphore {
	mut s := &Semaphore{}
	s.init(n)
	return s
}

// init sets the count of the semaphore to `n`.
pub fn (mut s Semaphore) init(n u32) {
	C.__v_sem_init(C.__v_sync_counter(&s.h), i64(n))
}

// post increments the count of the semaphore.
pub fn (mut s Semaphore) post() {
	C.__v_sem_post(C.__v_sync_counter(&s.h))
}

// wait waits until the count is positive, and decrements it.
pub fn (mut s Semaphore) wait() {
	C.__v_sem_wait(C.__v_sync_counter(&s.h))
}

// try_wait decrements the count if it is positive, and reports whether it
// did.
pub fn (mut s Semaphore) try_wait() bool {
	return C.__v_sem_try_wait(C.__v_sync_counter(&s.h))
}

// timed_wait is wait, giving up after `timeout`.  It reports whether it
// decremented the count.
pub fn (mut s Semaphore) timed_wait(timeout time.Duration) bool {
	return C.__v_sem_timed_wait(C.__v_sync_counter(&s.h), i64(timeout))
}

// destroy releases the resources of the semaphore.
pub fn (mut s Semaphore) destroy() {
}

// WaitGroup waits for a collection of tasks to finish.
pub struct WaitGroup {
mut:
	h voidptr
}

// new_waitgroup returns a new WaitGroup.
pub fn new_waitgroup() &WaitGroup {
	return &WaitGroup{}
}

// init initializes the wait group (optional).
pub fn (mut wg WaitGroup) init() {
	C.__v_sync_counter(&wg.h)
}

// add adds `delta` tasks to the group.
pub fn (mut wg WaitGroup) add(delta int) {
	C.__v_wg_add(C.__v_sync_counter(&wg.h), i64(delta))
}

// done marks one task as finished.
pub fn (mut wg WaitGroup) done() {
	C.__v_wg_add(C.__v_sync_counter(&wg.h), -1)
}

// wait waits until all tasks are finished.
pub fn (mut wg WaitGroup) wait() {
	C.__v_wg_wait(C.__v_sync_counter(&wg.h))
}

// Once runs a function only once.
pub struct Once {
mut:
	m     Mutex
	count u32
}

// new_once returns a new Once.
pub fn new_once() &Once {
	return &Once{}
}

// do runs `f` if no call of do or do_with_param ran yet.
pub fn (mut o Once) do(f fn ()) {
	if C.atomic_load_u32(&o.count) < 1 {
		o.m.lock()
		if o.count < 1 {
			f()
			C.atomic_store_u32(&o.count, 1)
		}
		o.m.unlock()
	}
}

// do_with_param runs `f(param)` if no call of do or do_with_param ran yet.
pub fn (mut o Once) do_with_param(f fn (voidptr), param voidptr) {
	if C.atomic_load_u32(&o.count) < 1 {
		o.m.lock()
		if o.count < 1 {
			f(param)
			C.atomic_store_u32(&o.count, 1)
		}
		o.m.unlock()
	}
}
