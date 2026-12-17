// As reference fields must be set in struct literals, a global that would
// start out as a null reference, function or interface, or with such a
// field or element, needs an initializer, which may be null in unsafe.
module main

struct Node {
	next &Node
}

struct Plain {
	n int
}

__global (
	a &Node // { dg-error "the reference global 'a' needs an initializer, 'unsafe \\{ nil \\}' for a null one" }
	b fn () int // { dg-error "the function global 'b' needs an initializer" }
	c [4]&Node // { dg-error "global 'c' needs an initializer: its reference elements would be null" }
	d Node // { dg-error "global 'd' needs an initializer: its reference field 'Node.next' would be null; initialize the field" }
	e &Node    = unsafe { nil }
	f [4]&Node = unsafe { [4]&Node{} }
	g Plain
	h int
	i Node     = Node{
		next: unsafe { nil }
	}
)

fn main() {
	println('${voidptr(e)} ${f.len} ${g.n} ${h} ${voidptr(i.next)}')
}
