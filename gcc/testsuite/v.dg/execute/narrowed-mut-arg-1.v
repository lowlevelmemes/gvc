// A `mut` argument narrowed to what the parameter takes, itself a sum or an
// option, stays narrowed: the call replaces the variant only by another value
// of it.
struct A {
mut:
	n int
}

struct B {
mut:
	s string
}

type Inner = A | B
type Outer = Inner | int

fn replace(mut x Inner) {
	x = B{
		s: 'replaced'
	}
}

fn bump(mut a A) {
	a.n++
}

fn main() {
	mut o := Outer(Inner(A{
		n: 1
	}))
	if mut o is Inner {
		replace(mut o)
		if o is B {
			println(o.s)
		}
	}
	println(o)
	mut p := Inner(A{
		n: 2
	})
	if mut p is A {
		bump(mut p)
		println(p.n)
	}
	println(p)
}

// { dg-output-file "narrowed-mut-arg-1.out" }
