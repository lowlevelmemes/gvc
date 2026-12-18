// A reference is no condition, also of a C for loop, as V's documentation
// has it outside translated files.
module main

struct Node {
	next &Node = unsafe { nil }
	v    int
}

fn main() {
	n := &Node{
		v: 1
	}
	for c := n; c; c = c.next { // { dg-error "non-.bool. type '&Node' used as for condition" }
		println(c.v)
	}
}
