// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// The first field of a struct has its address, but another type.
struct Child {
	value int
}

struct Outer {
mut:
	child Child
	ref   &Child = unsafe { nil }
}

fn main() {
	mut o := Outer{
		child: Child{7}
	}
	o.ref = &o.child
	println(o)
}

// { dg-output-file "strict-guard-type-1.out" }
