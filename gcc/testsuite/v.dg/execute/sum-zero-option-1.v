// As with the official compiler, the zero value of a sum is that of its
// first variant, none for an option, also in a struct and for an omitted
// field.
module main

type MyType4 = ?string | bool

struct Test {
	d MyType4
}

struct Branch {
	x     int
	child ?&Node
}

type Node = Branch | int

struct Holder {
	node Node
}

fn main() {
	t := Test{}
	println(t.d)
	x := MyType4{}
	println(x)
	println(t.d == MyType4(?string(none)))
	h := Holder{}
	node := h.node
	if node is Branch {
		println(node.child == none)
	}
}

// { dg-do run }
// { dg-output "MyType4\\(Option\\(none\\)\\)(\r\n|\n|\r)MyType4\\(Option\\(none\\)\\)(\r\n|\n|\r)true(\r\n|\n|\r)true" }
