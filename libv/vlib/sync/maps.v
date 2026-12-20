// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module sync

// Map is a map with a lock, for threads to share by reference.  The lock
// protects the map, not the values in it.
@[heap]
pub struct Map[K, V] {
mut:
	mu   &Mutex = new_mutex()
	data map[K]V
}

// new_map returns an empty Map.
pub fn new_map[K, V]() Map[K, V] {
	return Map[K, V]{}
}

// load returns the value of `key` and true, or the zero value and false
// if the map has no such key.
@[unsafe: null]
pub fn (m &Map[K, V]) load(key K) (V, bool) {
	lock_ref(m.mu)
	defer {
		unlock_ref(m.mu)
	}
	if v := m.data[key] {
		return v, true
	}
	return unsafe { m.data[key] }, false
}

// store sets the value of `key`.
pub fn (mut m Map[K, V]) store(key K, value V) {
	m.mu.lock()
	defer {
		m.mu.unlock()
	}
	m.data[key] = value
}

// delete removes `key`.
pub fn (mut m Map[K, V]) delete(key K) {
	m.mu.lock()
	defer {
		m.mu.unlock()
	}
	m.data.delete(key)
}

// has reports whether the map has `key`.
pub fn (m &Map[K, V]) has(key K) bool {
	lock_ref(m.mu)
	defer {
		unlock_ref(m.mu)
	}
	return key in m.data
}

// len returns the number of keys.
pub fn (m &Map[K, V]) len() int {
	lock_ref(m.mu)
	defer {
		unlock_ref(m.mu)
	}
	return m.data.len
}

// clear removes all keys.
pub fn (mut m Map[K, V]) clear() {
	m.mu.lock()
	defer {
		m.mu.unlock()
	}
	m.data.clear()
}

// keys returns the keys, in insertion order.
pub fn (m &Map[K, V]) keys() []K {
	lock_ref(m.mu)
	defer {
		unlock_ref(m.mu)
	}
	return m.data.keys()
}

// values returns the values, in the insertion order of their keys.
pub fn (m &Map[K, V]) values() []V {
	lock_ref(m.mu)
	defer {
		unlock_ref(m.mu)
	}
	return m.data.values()
}

const concurrent_map_shards = 32

@[heap]
struct ConcurrentShard[K, V] {
mut:
	mutex &Mutex
	items map[K]V
}

// ConcurrentMap is a thread-safe map made of shards with a lock each, so
// that threads using different keys seldom wait for each other.
@[noinit]
pub struct ConcurrentMap[K, V] {
mut:
	shards []&ConcurrentShard[K, V]
}

// new_concurrent_map returns an empty ConcurrentMap.
pub fn new_concurrent_map[K, V]() &ConcurrentMap[K, V] {
	mut m := &ConcurrentMap[K, V]{}
	for _ in 0 .. concurrent_map_shards {
		m.shards << &ConcurrentShard[K, V]{
			mutex: new_mutex()
		}
	}
	return m
}

// shard returns the shard of `key`, chosen by a hash of it: of its address
// for references, of its length and first and last bytes for strings, and
// of its first 16 bytes in decimal for other types, like the official
// sync module does, so that range visits keys in the same order.
fn (m &ConcurrentMap[K, V]) shard(key K) &ConcurrentShard[K, V] {
	mut h := u64(0)
	$if K is $pointer {
		a := u64(voidptr(key))
		h = a ^ (a >> 5) ^ (a >> 17)
	} $else $if K is string {
		h = u64(key.len)
		if key.len > 0 {
			h = h * 31 + key[0]
			h = h * 31 + key[key.len - 1]
		}
	} $else {
		s := key.str()
		h = u64(s.len * 31 + 7)
		for i := 0; i < s.len && i < 16; i++ {
			h = h * 31 + s[i]
		}
	}
	return m.shards[h % concurrent_map_shards]
}

// The shards are separate storage that each has a lock, which methods of an
// immutable reference to the map change: as V's documentation has it for such
// container lookups, in `unsafe` code.

// store sets the value of `key`.
pub fn (m &ConcurrentMap[K, V]) store(key K, value V) {
	mut s := unsafe { m.shard(key) }
	s.mutex.lock()
	defer {
		s.mutex.unlock()
	}
	s.items[key] = value
}

// load returns the value of `key`, or none.
pub fn (m &ConcurrentMap[K, V]) load(key K) ?V {
	mut s := unsafe { m.shard(key) }
	s.mutex.lock()
	defer {
		s.mutex.unlock()
	}
	return s.items[key] or { return none }
}

// load_or_store returns the value of `key` and true if the map has the
// key, and otherwise stores `value` and returns it and false.
pub fn (m &ConcurrentMap[K, V]) load_or_store(key K, value V) (V, bool) {
	mut s := unsafe { m.shard(key) }
	s.mutex.lock()
	defer {
		s.mutex.unlock()
	}
	if v := s.items[key] {
		return v, true
	}
	s.items[key] = value
	return value, false
}

// delete removes `key`.
pub fn (m &ConcurrentMap[K, V]) delete(key K) {
	mut s := unsafe { m.shard(key) }
	s.mutex.lock()
	defer {
		s.mutex.unlock()
	}
	s.items.delete(key)
}

// range calls `f` with each key and its value until `f` returns false.
// Keys stored meanwhile may or may not be visited.
pub fn (m &ConcurrentMap[K, V]) range(f fn (key K, val V) bool) {
	for i in 0 .. m.shards.len {
		mut s := m.shards[i]
		s.mutex.lock()
		keys := s.items.keys()
		values := s.items.values()
		s.mutex.unlock()
		for j, k in keys {
			if !f(k, values[j]) {
				return
			}
		}
	}
}

// len returns the number of keys.
pub fn (m &ConcurrentMap[K, V]) len() int {
	mut n := 0
	for i in 0 .. m.shards.len {
		mut s := m.shards[i]
		s.mutex.lock()
		n += s.items.len
		s.mutex.unlock()
	}
	return n
}
