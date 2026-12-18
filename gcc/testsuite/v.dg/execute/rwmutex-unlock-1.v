// RwMutex.unlock releases a read lock too, when the mutex is locked for
// reading, as with the official compiler.
module main

import sync

fn main() {
	mut m := sync.new_rwmutex()
	m.rlock()
	m.unlock()
	m.lock()
	println('locked for writing')
	m.unlock()
	m.rlock()
	m.rlock()
	m.unlock()
	println(m.try_wlock())
	m.runlock()
	println(m.try_wlock())
	m.unlock()
}

// { dg-do run }
// { dg-output-file "rwmutex-unlock-1.out" }
