// A reference given to a `mut` parameter of a struct makes the parameter
// refer to what it refers to, as with the official compiler: the caller's
// struct stays as it is; a struct value given to it changes the caller's.
module main

struct Node {
mut:
	v        int
	children []&Node
}

fn walk(mut node Node) int {
	for node.children.len > 0 {
		node = node.children[0]
	}
	node.v += 100
	return node.v
}

fn set(mut node Node) {
	node = Node{
		v: 9
	}
}

fn main() {
	mut root := &Node{
		v: 1
	}
	root.children << &Node{
		v: 2
	}
	root.children[0].children << &Node{
		v: 3
	}
	println(walk(mut root))
	println('${root.v} ${root.children.len} ${root.children[0].children[0].v}')
	mut x := Node{
		v: 3
	}
	set(mut x)
	println(x.v)
}

// { dg-do run }
// { dg-output-file "mut-param-rebind-1.out" }
