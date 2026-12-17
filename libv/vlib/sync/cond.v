// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module sync

// Cond is a condition variable: threads holding its mutex wait on it until
// another thread signals it.
@[heap]
pub struct Cond {
mut:
	mutex   &Mutex
	inner   Mutex
	waiters []&Semaphore
}

// new_cond returns a condition variable for the mutex `m`.
pub fn new_cond(m &Mutex) &Cond {
	return &Cond{
		mutex: m
	}
}

// wait unlocks the mutex, waits until signal or broadcast wakes the
// thread, and locks the mutex again.  The caller must hold the mutex.
pub fn (mut c Cond) wait() {
	mut s := new_semaphore()
	c.inner.lock()
	c.waiters << s
	c.inner.unlock()
	unlock_ref(c.mutex)
	s.wait()
	lock_ref(c.mutex)
}

// signal wakes one waiting thread, if there is one.
pub fn (mut c Cond) signal() {
	c.inner.lock()
	if c.waiters.len > 0 {
		mut s := c.waiters[0]
		c.waiters.delete(0)
		s.post()
	}
	c.inner.unlock()
}

// broadcast wakes all waiting threads.
pub fn (mut c Cond) broadcast() {
	c.inner.lock()
	for mut s in c.waiters {
		s.post()
	}
	c.waiters.clear()
	c.inner.unlock()
}

// Barrier makes a fixed number of threads wait for each other.  It can be
// used again once they are released.
@[heap]
pub struct Barrier {
mut:
	mutex      &Mutex
	cond       &Cond
	n          int
	count      u64
	generation u64
}

// new_barrier returns a barrier for `n` threads; `n` must be positive.
pub fn new_barrier(n int) &Barrier {
	if n <= 0 {
		panic('sync.new_barrier: n must be positive')
	}
	m := new_mutex()
	return &Barrier{
		mutex: m
		cond:  new_cond(m)
		n:     n
	}
}

// wait waits until `n` threads called it, and releases them all.  It
// returns true in exactly one of them, the last to arrive.
pub fn (mut b Barrier) wait() bool {
	b.mutex.lock()
	defer {
		b.mutex.unlock()
	}
	generation := b.generation
	b.count++
	if b.count == u64(b.n) {
		b.count = 0
		b.generation++
		b.cond.broadcast()
		return true
	}
	for generation == b.generation {
		b.cond.wait()
	}
	return false
}

// Latch is a counter that threads can wait for to reach zero.
@[heap]
pub struct Latch {
mut:
	mutex &Mutex
	cond  &Cond
	count int
}

// new_latch returns a latch that counts down from `n`, which must not be
// negative.
pub fn new_latch(n int) &Latch {
	if n < 0 {
		panic('sync.new_latch: n must not be negative')
	}
	m := new_mutex()
	return &Latch{
		mutex: m
		cond:  new_cond(m)
		count: n
	}
}

// count_down decrements the counter, if it is not zero yet, and releases
// the waiting threads when it reaches zero.
pub fn (mut l Latch) count_down() {
	l.mutex.lock()
	defer {
		l.mutex.unlock()
	}
	if l.count > 0 {
		l.count--
		if l.count == 0 {
			l.cond.broadcast()
		}
	}
}

// wait waits until the counter is zero.
pub fn (mut l Latch) wait() {
	l.mutex.lock()
	defer {
		l.mutex.unlock()
	}
	for l.count > 0 {
		l.cond.wait()
	}
}

// count returns the counter.
pub fn (mut l Latch) count() int {
	l.mutex.lock()
	defer {
		l.mutex.unlock()
	}
	return l.count
}

// Phaser is a reusable barrier whose number of parties can change.
@[heap]
pub struct Phaser {
mut:
	mutex   &Mutex
	cond    &Cond
	parties int
	arrived u64
	phase   u64
}

// new_phaser returns a phaser without parties, in phase 0.
pub fn new_phaser() &Phaser {
	m := new_mutex()
	return &Phaser{
		mutex: m
		cond:  new_cond(m)
	}
}

// register adds a party.
pub fn (mut p Phaser) register() {
	p.mutex.lock()
	defer {
		p.mutex.unlock()
	}
	p.parties++
}

// arrive_and_wait marks the arrival of a party, and waits until all
// parties arrived, which ends the phase.  It returns the number of that
// phase; without parties it returns the current phase at once.
pub fn (mut p Phaser) arrive_and_wait() u64 {
	p.mutex.lock()
	defer {
		p.mutex.unlock()
	}
	phase := p.phase
	if p.parties == 0 {
		return phase
	}
	p.arrived++
	if p.arrived == u64(p.parties) {
		p.arrived = 0
		p.phase++
		p.cond.broadcast()
		return phase
	}
	for phase == p.phase {
		p.cond.wait()
	}
	return phase
}

// arrive_and_deregister marks the arrival of a party and removes it,
// without waiting; if the other parties already arrived, that ends the
// phase.  It returns the number of the phase.
pub fn (mut p Phaser) arrive_and_deregister() u64 {
	p.mutex.lock()
	defer {
		p.mutex.unlock()
	}
	phase := p.phase
	if p.parties == 0 {
		return phase
	}
	p.parties--
	if p.parties == 0 || p.arrived >= u64(p.parties) {
		p.arrived = 0
		p.phase++
		p.cond.broadcast()
	}
	return phase
}

// phase_number returns the number of the current phase.
pub fn (p &Phaser) phase_number() u64 {
	lock_ref(p.mutex)
	defer {
		unlock_ref(p.mutex)
	}
	return p.phase
}

// StampedLock is a read/write lock that also allows optimistic reads:
// reads without a lock, validated afterwards with the stamp of the lock.
@[heap]
pub struct StampedLock {
mut:
	mutex   &Mutex
	cond    &Cond
	readers int
	writing bool
	version u64
}

// new_stamped_lock returns an unlocked stamped lock.
pub fn new_stamped_lock() &StampedLock {
	m := new_mutex()
	return &StampedLock{
		mutex:   m
		cond:    new_cond(m)
		version: 1
	}
}

// try_optimistic_read returns a stamp for an optimistic read, or 0 while
// a writer holds the lock.
pub fn (mut l StampedLock) try_optimistic_read() u64 {
	l.mutex.lock()
	defer {
		l.mutex.unlock()
	}
	return if l.writing { u64(0) } else { l.version }
}

// validate reports whether no writer took the lock since the stamp was
// returned, nor holds it now.
pub fn (mut l StampedLock) validate(stamp u64) bool {
	l.mutex.lock()
	defer {
		l.mutex.unlock()
	}
	return stamp != 0 && !l.writing && l.version == stamp
}

// read_lock locks for reading, waiting while a writer holds the lock.
pub fn (mut l StampedLock) read_lock() {
	l.mutex.lock()
	defer {
		l.mutex.unlock()
	}
	for l.writing {
		l.cond.wait()
	}
	l.readers++
}

// read_unlock releases a read lock.
pub fn (mut l StampedLock) read_unlock() {
	l.mutex.lock()
	defer {
		l.mutex.unlock()
	}
	l.readers--
	if l.readers == 0 {
		l.cond.broadcast()
	}
}

// write_lock locks for writing, waiting while readers or a writer hold
// the lock.
pub fn (mut l StampedLock) write_lock() {
	l.mutex.lock()
	defer {
		l.mutex.unlock()
	}
	for l.writing || l.readers > 0 {
		l.cond.wait()
	}
	l.writing = true
}

// write_unlock releases the write lock, which invalidates the stamps
// returned before.
pub fn (mut l StampedLock) write_unlock() {
	l.mutex.lock()
	defer {
		l.mutex.unlock()
	}
	l.writing = false
	l.version++
	if l.version == 0 {
		l.version = 1
	}
	l.cond.broadcast()
}

// Parker lets threads sleep until another thread wakes them by their
// thread_id().
@[heap]
pub struct Parker {
mut:
	mutex   &Mutex
	cond    &Cond
	permits map[u64]bool
}

// new_parker returns a parker.
pub fn new_parker() &Parker {
	m := new_mutex()
	return &Parker{
		mutex: m
		cond:  new_cond(m)
	}
}

// park waits until unpark is called with the id of the calling thread.  It
// returns at once if that happened already since the last park.
pub fn (mut p Parker) park() {
	tid := thread_id()
	p.mutex.lock()
	defer {
		p.mutex.unlock()
	}
	for tid !in p.permits {
		p.cond.wait()
	}
	p.permits.delete(tid)
}

// unpark wakes the thread `tid` if it is parked, and otherwise makes its
// next park return at once.
pub fn (mut p Parker) unpark(tid u64) {
	p.mutex.lock()
	defer {
		p.mutex.unlock()
	}
	p.permits[tid] = true
	p.cond.broadcast()
}
