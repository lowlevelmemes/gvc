// A type that holds itself by value, through fields, sum variants, options
// or fixed arrays, has no layout, and is refused as with the official V
// compiler for sum types.
struct Empty {}

struct Node {
	value int
	left  Tree // { dg-error "sum type 'Tree' cannot be defined recursively: field 'Node.left' closes the cycle" }
}

type Tree = Empty | Node

struct A {
	b B
}

struct B {
	x int
	a ?A // { dg-error "struct 'A' cannot be defined recursively: field 'B.a' closes the cycle" }
}

struct S {
	x int
	s [2]S // { dg-error "struct 'S' cannot be defined recursively: field 'S.s' closes the cycle" }
}

fn main() {
	t := Tree(Empty{})
	println(t)
	println(sizeof(A))
	println(sizeof(S))
}
