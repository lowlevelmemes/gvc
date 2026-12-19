// { dg-options "-fv-strictly-conforming" }
// As with the official compiler, a plain capture of a shared variable refers
// to its value, without locking it.
module main

struct Box {
mut:
	v int
}

fn main() {
	shared b := Box{
		v: 3
	}
	f := fn [b] () int {
		return b.v
	}
	lock b {
		b.v = 4
	}
	println(f())
	rlock b {
		println(b.v)
	}
}

// { dg-output-file "atomic-3.out" }
