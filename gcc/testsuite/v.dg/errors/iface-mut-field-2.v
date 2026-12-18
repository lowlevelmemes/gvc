// An interface with mutable fields is made only from what may be
// modified, which it refers to, as with the official compiler.
module main

interface II {
mut:
	f int
}

interface Named {
	f int
}

struct AA {
mut:
	f int
}

fn main() {
	a := AA{}
	i := II(a) // { dg-error "'a' is immutable, declare it with 'mut' to make it mutable" }
	n := Named(a)
	println('${i.f} ${n.f}')
}
