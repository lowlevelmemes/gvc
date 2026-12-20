// { dg-do run }
// { dg-output-file "iface-immutable-ref-1.out" }
// An interface made of a reference to something immutable holds a copy, which
// may be changed through it, and one made of a mutable variable refers to it.

struct Pair {
mut:
	n int
	s string
}

fn (p Pair) val() int {
	return p.n
}

fn (mut p Pair) inc() int {
	p.n++
	p.s = 'changed ${p.n}'
	return p.n
}

struct Outer {
	in Pair
}

interface Incs {
mut:
	inc() int
}

interface Vals {
	val() int
}

const c = Pair{1, 'const'}
const o = Outer{Pair{5, 'in'}}

fn main() {
	mut a := Incs(&c)
	println(a.inc())
	println(c)
	mut b := Vals(&c)
	if mut b is Pair {
		b.n = 70
		println(b.n)
	}
	println(c.n)
	mut d := Incs(&o.in)
	println(d.inc())
	println(o.in.n)
	x := Pair{3, 'x'}
	mut e := Incs(&x)
	println(e.inc())
	println(x.n)
	mut y := Pair{4, 'y'}
	mut f := Incs(&y)
	println(f.inc())
	println('${y.n} ${y.s}')
}
