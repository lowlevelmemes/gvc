// { dg-do compile }
// What refers to a constant cannot change it, and a constant global has its
// value from the start.

struct Aa {
mut:
	n int
}

struct Bb {
mut:
	a &Aa
}

interface Reads {
	n int
}

const c = Aa{5}

fn make() string {
	return 'abc' + 'd'
}

__global const bad = make() // { dg-error "const global 'bad' must be initialized with a constant expression" }

fn change(mut r Reads) {
	r.n = 2 // { dg-error "field 'n' of interface 'Reads' is immutable" }
}

fn main() {
	mut l := []&Aa{}
	l << &c // { dg-error "cannot have mutable reference to constant 'c'" }
	mut b := Bb{&c} // { dg-error "'c' is immutable, cannot have a mutable reference to an immutable object" }
	b.a.n = 6
	mut x := Aa{1}
	change(mut x)
	println(bad)
}
