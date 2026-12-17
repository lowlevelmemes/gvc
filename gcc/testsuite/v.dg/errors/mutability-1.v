// As V's documentation and the official V compiler have it, a field may be
// modified if its struct may be and it is declared mutable, what a
// reference points to may be modified through the reference if the
// reference may be, writes through dereferences need unsafe, and a mutable
// variable cannot be a reference to an immutable value.
module main

struct Big {
	c u64
mut:
	m u64
}

struct Outer {
	Big
mut:
	r &Big = unsafe { nil }
}

fn set(mut b Big) {
	b.c = 1 // { dg-error "field 'c' of struct 'Big' is immutable" }
	b.m = 2
	b.c++ // { dg-error "field 'c' of struct 'Big' is immutable" }
}

fn through(p &Big, mut q Big) {
	p.m = 3 // { dg-error "cannot modify 'p.m': the value is immutable" }
	q.m = 4
}

fn main() {
	b := Big{}
	b.m = 5 // { dg-error "cannot modify 'b.m': the value is immutable" }
	mut o := Outer{}
	o.m = 6
	mut y := 1
	mut q := &y
	*q = 9 // { dg-error "modifying variables via dereferencing can only be done in 'unsafe' blocks" }
	unsafe {
		*q = 10
	}
	s := Big{}
	mut r := &s // { dg-error "'s' is immutable, cannot have a mutable reference to it" }
	mut t := Big{}
	mut u := &t
	u.m = 7
	println('${b.m} ${o.m} ${y} ${r.m} ${u.m}')
}
