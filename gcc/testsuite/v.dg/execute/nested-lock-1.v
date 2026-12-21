// A thread that locks what it holds for writing panics, as with the official
// compiler, rather than waiting for itself forever.
// { dg-do run }
// { dg-output-file "nested-lock-1.out" }

import sync

struct Box {
mut:
	n int
}

fn shared_twice() {
	defer {
		if msg := recover() {
			println(msg)
		}
	}
	shared b := Box{}
	f := fn [shared b] () {
		lock b {
			b.n++
		}
	}
	lock b {
		f()
	}
	println('unreachable')
}

fn read_in_write() {
	defer {
		if msg := recover() {
			println(msg)
		}
	}
	shared b := Box{}
	f := fn [shared b] () int {
		rlock b {
			return b.n
		}
	}
	lock b {
		println(f())
	}
	println('unreachable')
}

fn rwmutex_read_in_write() {
	defer {
		if msg := recover() {
			println(msg)
		}
	}
	mut m := sync.new_rwmutex()
	m.@lock()
	m.@rlock()
	println('unreachable')
}

fn main() {
	shared_twice()
	read_in_write()
	rwmutex_read_in_write()
	println('done')
}
