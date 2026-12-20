// Thread-local storage keeps the references in it alive, gives none that a
// thread did not set, and is not that of other storage once destroyed.
// { dg-do run }

import sync

@[heap]
struct Item {
	n int
	s string
}

fn make(n int) &Item {
	return &Item{
		n: n
		s: 'item ${n}'
	}
}

fn other(mut t sync.ThreadLocalStorage[&Item]) bool {
	if x := t.get() {
		println(x.n)
		return false
	}
	t.set(make(7)) or { return false }
	y := t.get() or { return false }
	return y.n == 7
}

fn overwrite(n int) int {
	a := [64]int{init: n}
	mut t := 0
	for x in a {
		t += x
	}
	return t
}

fn main() {
	mut t := sync.new_tls[&Item](make(1))!
	t.set(make(2))!
	assert overwrite(0) == 0
	mut junk := []string{}
	for i in 0 .. 200000 {
		junk << 'junk ${i}'
		if junk.len > 1000 {
			junk = []string{}
		}
	}
	x := t.get()!
	assert x.n == 2 && x.s == 'item 2'
	assert (spawn other(mut t)).wait()
	assert t.get()!.n == 2
	mut numbers := sync.new_tls[int](5)!
	mut copy_ := numbers
	numbers.destroy()!
	mut refs := sync.new_tls[&Item](make(3))!
	copy_.set(0x1234) or { assert err.msg() != '' }
	assert refs.get()!.n == 3
	assert copy_.get()! == 0
	copy_.destroy() or { assert err.msg() != '' }
	assert refs.get()!.n == 3
}
