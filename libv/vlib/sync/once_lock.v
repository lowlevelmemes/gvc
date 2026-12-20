// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module sync

// OnceLock holds a value that is set at most once.
@[heap]
pub struct OnceLock[T] {
mut:
	mutex &Mutex
	done  bool
	value T
}

// new_once_lock returns an empty OnceLock.
pub fn new_once_lock[T]() &OnceLock[T] {
	return &OnceLock[T]{
		mutex: new_mutex()
	}
}

// get returns the value, or none if it is not set yet.
pub fn (o &OnceLock[T]) get() ?T {
	lock_ref(o.mutex)
	defer {
		unlock_ref(o.mutex)
	}
	if o.done {
		return o.value
	}
	return none
}

// set sets the value if it is not set yet, and reports whether it did.
pub fn (mut o OnceLock[T]) set(value T) bool {
	o.mutex.lock()
	defer {
		o.mutex.unlock()
	}
	if o.done {
		return false
	}
	o.value = value
	o.done = true
	return true
}

// get_or_init returns the value, setting it to `f()` first if it is not
// set yet.  `f` runs with the lock held: it must not use the OnceLock.
pub fn (mut o OnceLock[T]) get_or_init(f fn () T) T {
	o.mutex.lock()
	defer {
		o.mutex.unlock()
	}
	if !o.done {
		o.value = f()
		o.done = true
	}
	return o.value
}

// LazyLock holds a value computed by a function the first time it is
// needed.
@[heap]
pub struct LazyLock[T] {
mut:
	inner &OnceLock[T]
	init  fn () T = unsafe { nil }
}

// new_lazy_lock returns a LazyLock whose value is `f()`.
pub fn new_lazy_lock[T](f fn () T) &LazyLock[T] {
	return &LazyLock[T]{
		inner: new_once_lock[T]()
		init:  f
	}
}

// get returns the value, computing it on the first call.
pub fn (mut l LazyLock[T]) get() T {
	return l.inner.get_or_init(l.init)
}

// ManyTimes runs a function a given number of times at most, like Once
// does once.
pub struct ManyTimes {
mut:
	m RwMutex
pub:
	times u64 = 1 // the most times do runs a function
	count u64 // the number of times do ran a function
}

// new_many_times returns a ManyTimes that runs functions `times` times.
pub fn new_many_times(times u64) &ManyTimes {
	return &ManyTimes{
		times: times
	}
}

// do runs `f` unless do ran functions `times` times already.
pub fn (mut m ManyTimes) do(f fn ()) {
	if C.atomic_load_u64(&m.count) < m.times {
		m.m.lock()
		defer {
			m.m.unlock()
		}
		if m.count < m.times {
			// A function that panics ran, too.
			defer {
				C.atomic_store_u64(&m.count, m.count + 1)
			}
			f()
		}
	}
}

const counter_shards = 64

@[aligned: 64]
struct CounterShard {
mut:
	value u64
}

// ShardedCounter is a counter that threads can add to without contending
// with each other much: each adds to one of several shards.
pub struct ShardedCounter {
mut:
	shards [counter_shards]CounterShard
}

// add adds `delta` to the counter.
pub fn (mut c ShardedCounter) add(delta u64) {
	// Fibonacci hashing of the thread id: its top six bits.
	i := int((thread_id() * u64(0x9e3779b97f4a7c15)) >> 58)
	C.atomic_fetch_add_u64(&c.shards[i].value, delta)
}

// value returns the counter.
pub fn (c &ShardedCounter) value() u64 {
	mut sum := u64(0)
	for i in 0 .. counter_shards {
		sum += C.atomic_load_u64(&c.shards[i].value)
	}
	return sum
}

// SpinLock is a lock that waits by spinning, for very short critical
// sections.
@[noinit]
pub struct SpinLock {
mut:
	locked  u8
	padding [63]u8
}

// new_spin_lock returns an unlocked spin lock.
pub fn new_spin_lock() &SpinLock {
	return &SpinLock{}
}

// lock locks the spin lock, spinning until it is available.
pub fn (s &SpinLock) lock() {
	for !s.try_lock() {
		mut spins := 0
		for C.atomic_load_byte(&s.locked) != 0 {
			spins++
			if spins == 100 {
				C.__v_thread_yield()
				spins = 0
			}
		}
	}
}

// try_lock locks the spin lock if it is available, and reports whether it
// did.
pub fn (s &SpinLock) try_lock() bool {
	mut expected := u8(0)
	return C.atomic_load_byte(&s.locked) == 0
		&& C.atomic_compare_exchange_weak_byte(&s.locked, &expected, 1)
}

// unlock unlocks the spin lock.
pub fn (s &SpinLock) unlock() {
	C.atomic_store_byte(&s.locked, 0)
}

// destroy releases the resources of the spin lock.
pub fn (s &SpinLock) destroy() {
}
