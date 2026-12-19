// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// The official compiler prints the elements of an array of a struct in that
// struct as circular.

struct A {
mut:
	c []A
	n int
}

struct B {
mut:
	m map[string]B
	n int
}

struct D {
mut:
	e []E
	n int
}

struct E {
mut:
	d []D
	n int
}

struct F {
mut:
	c ?[]F
	n int
}

struct G {
mut:
	c [][]G
	n int
}

struct H {
mut:
	a A
	n int
}

fn main() {
	mut a := A{
		n: 1
	}
	a.c << A{
		n: 2
	}
	a.c << A{
		n: 3
		c: [A{
			n: 4
		}]
	}
	println(a)
	println(a.c)
	mut b := B{
		n: 1
	}
	b.m['x'] = B{
		n: 2
	}
	println(b)
	mut d := D{
		n: 1
	}
	mut e := E{
		n: 2
	}
	e.d << D{
		n: 3
	}
	d.e << e
	println(d)
	mut f := F{
		n: 1
		c: [F{
			n: 2
		}]
	}
	println(f)
	mut g := G{
		n: 1
		c: [[G{
			n: 2
		}]]
	}
	println(g)
	println(H{
		a: a
	})
}

// { dg-output-file "strict-array-self-1.out" }
