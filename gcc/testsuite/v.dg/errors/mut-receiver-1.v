// As the official V compiler has it, a method with a mut receiver, of a
// struct or of an interface, needs a receiver that may be modified.
module main

interface Bumper {
mut:
	bump()
}

struct Inner {
mut:
	n int
}

struct Outer {
	inner Inner
mut:
	m int
}

fn (mut o Outer) inc() {
	o.m++
}

fn (mut i Inner) bump() {
	i.n++
}

fn via(b Bumper) {
	mut c := b
	c.bump()
}

fn main() {
	o := Outer{}
	o.inc() // { dg-error "the receiver of 'inc' is immutable, but the method needs a mutable one" }
	mut t := Outer{}
	t.inc()
	t.inner.bump() // { dg-error "the receiver of 'bump' is immutable, but the method needs a mutable one" }
	b := Bumper(Inner{})
	b.bump() // { dg-error "the receiver of 'bump' is immutable, but the method needs a mutable one" }
	via(b)
	unsafe {
		o.inc()
	}
	println('${o} ${t}')
}
