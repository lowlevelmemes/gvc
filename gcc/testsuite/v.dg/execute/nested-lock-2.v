// Other threads wait for a lock that one holds, and a thread may read what
// it reads already: only the thread that holds a lock for writing panics.
// { dg-do run }
// { dg-output-file "nested-lock-2.out" }

import sync
import time

struct Box {
mut:
	n int
}

fn bump(shared b Box) {
	lock b {
		time.sleep(20 * time.millisecond)
		b.n++
	}
}

fn take(mut m sync.RwMutex) bool {
	return m.try_wlock()
}

fn main() {
	shared b := Box{}
	threads := [spawn bump(shared b), spawn bump(shared b)]
	lock b {
		b.n += 10
	}
	threads.wait()
	f := fn [shared b] () int {
		rlock b {
			return b.n
		}
	}
	rlock b {
		println(f())
	}
	mut m := sync.new_rwmutex()
	m.@rlock()
	m.@rlock()
	m.runlock()
	m.runlock()
	m.@lock()
	t := spawn take(mut m)
	println(t.wait())
	m.unlock()
	println(m.try_wlock())
	m.unlock()
}
