// { dg-do run }
// { dg-output-file "iface-heap-var-1.out" }
// An interface refers to a mutable variable of a @[heap] struct, as with the
// official compiler, and holds a copy of others.

@[heap]
struct Hh {
mut:
	n int
}

struct Ss {
mut:
	n int
}

fn (mut h Hh) inc() int {
	h.n++
	return h.n
}

fn (mut s Ss) inc() int {
	s.n++
	return s.n
}

interface Incs {
mut:
	inc() int
}

fn make() (Incs, &Hh) {
	mut h := Hh{10}
	i := Incs(h)
	return i, &h
}

fn main() {
	mut h := Hh{1}
	mut a := Incs(h)
	println(a.inc())
	println(h.n)
	h.n = 7
	println(a.inc())
	mut s := Ss{1}
	mut b := Incs(s)
	println(b.inc())
	println(s.n)
	mut i, r := make()
	println(i.inc())
	println(r.n)
}
