// As with the official V compiler, a reference or function field without a
// default value cannot be left out of a struct literal, where it would be
// null.
module main

struct Node {
	next &Node
	v    int
}

struct Handler {
	cb fn () int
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
	f := Fine{}
	g := Handler{
		cb: one
	}
	m := unsafe { Node{} }
	println('${n.v} ${voidptr(h.cb)} ${f.o == none} ${g.cb()} ${m.v}')
}
