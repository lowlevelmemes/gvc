// As with the official V compiler, a reference field without a default value
// cannot be left out of a struct literal, where it would be null, also in
// unsafe code; nor, outside unsafe code, can a function or interface field,
// which the official compiler only notes.
module main

struct Node {
	next &Node
	v    int
}

struct Handler {
	cb fn () int
}

interface Shape {
	area() int
}

struct Shaped {
	s Shape
}

struct Fine {
	p  &int     = unsafe { nil }
	cb fn () int = unsafe { nil }
	o  ?fn () int
}

fn one() int {
	return 1
}

fn main() {
	n := Node{ // { dg-error "reference field 'Node.next' must be initialized" }
		v: 1
	}
	h := Handler{} // { dg-error "uninitialized 'fn' struct fields are not allowed" }
	sh := Shaped{} // { dg-error "interface field 'Shaped.s' must be initialized" }
	f := Fine{}
	g := Handler{
		cb: one
	}
	m := unsafe { Node{} } // { dg-error "reference field 'Node.next' must be initialized" }
	println('${n.v} ${voidptr(h.cb)} ${f.o == none} ${g.cb()} ${m.v} ${voidptr(&sh)}')
}
