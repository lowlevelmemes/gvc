// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module sync

fn C.__v_tls_create(key &u64) int
fn C.__v_tls_delete(key u64) int
fn C.__v_tls_set(key u64, value voidptr) int
fn C.__v_tls_get(key u64) voidptr
fn C.__v_issue_compatible() bool

// ThreadLocalStorage holds a value of type T for each thread: a number, a
// rune or a pointer.  Threads other than the one that created it start
// with a zero value, and without a reference.
@[noinit]
struct ThreadLocalStorage[T] {
mut:
	key    u64
	in_use bool
}

union TlsWord {
mut:
	p   voidptr
	u   u64
	f32 f32
	f64 f64
}

fn tls_word[T](value T) !voidptr {
	mut w := TlsWord{}
	$if T is f32 {
		unsafe {
			w.f32 = value
		}
	} $else $if T is f64 {
		unsafe {
			w.f64 = value
		}
	} $else $if T is voidptr {
		unsafe {
			w.p = value
		}
	} $else $if T is $pointer {
		unsafe {
			w.p = voidptr(value)
		}
	} $else $if T is rune {
		unsafe {
			w.u = u64(value)
		}
	} $else $if T is $int {
		unsafe {
			w.u = u64(value)
		}
	} $else {
		return error('Unsupported data type `${T.name}` to voidptr')
	}
	return unsafe { w.p }
}

fn tls_value[T](p voidptr) T {
	w := TlsWord{
		p: p
	}
	$if T is f32 {
		return unsafe { w.f32 }
	} $else $if T is f64 {
		return unsafe { w.f64 }
	} $else $if T is voidptr {
		return p
	} $else $if T is $pointer {
		return unsafe { T(p) }
	} $else {
		return T(unsafe { w.u })
	}
}

// new_tls returns thread-local storage whose value in the calling thread
// is `value`.  T must be a number, a rune or a pointer.
pub fn new_tls[T](value T) !ThreadLocalStorage[T] {
	$if T !is $int && T !is f32 && T !is f64 && T !is $pointer && T !is voidptr {
		return error('new_tls: invalid type ${T.name}')
	}
	mut key := u64(0)
	if C.__v_tls_create(&key) != 0 {
		return error('new_tls: Failed to allocate TLS index')
	}
	if C.__v_tls_set(key, tls_word(value)!) != 0 {
		return error('new_tls: Failed to initialize TLS value: ${value}')
	}
	return ThreadLocalStorage[T]{
		key:    key
		in_use: true
	}
}

// set sets the value of the calling thread.
pub fn (mut t ThreadLocalStorage[T]) set(value T) ! {
	if !t.in_use {
		return error('set: TLS storage is already destroyed')
	}
	if C.__v_tls_set(t.key, tls_word(value)!) != 0 {
		return error('set: Failed to update TLS value: ${value}')
	}
}

// get returns the value of the calling thread.  It returns an error where
// that is a reference that the thread did not set.
pub fn (mut t ThreadLocalStorage[T]) get() !T {
	if !t.in_use {
		return error('get: TLS storage is already destroyed')
	}
	p := C.__v_tls_get(t.key)
	$if T is $pointer && T !is voidptr {
		if isnil(p) && !C.__v_issue_compatible() {
			return error('get: the thread has no TLS value')
		}
	}
	return tls_value[T](p)
}

// destroy releases the storage.
pub fn (mut t ThreadLocalStorage[T]) destroy() ! {
	if C.__v_tls_delete(t.key) != 0 {
		return error('destroy: Failed to release TLS resources')
	}
	t.in_use = false
}
