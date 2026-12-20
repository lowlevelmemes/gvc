// No reference to a field that all variants of a mutable sum have is made
// outside unsafe code.
// { dg-do compile }

struct Aa {
mut:
	n int
}

struct Bb {
mut:
	x u64
	n int
}

type Either = Aa | Bb

struct Holder {
mut:
	e Either
}

fn main() {
	mut h := Holder{
		e: Aa{1}
	}
	p := &h.e.n // { dg-error "cannot take the address of the payload of a mutable sum type outside 'unsafe'" }
	println(*p)
	q := unsafe { &h.e.n }
	println(*q)
}
