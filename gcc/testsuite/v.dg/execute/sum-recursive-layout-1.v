// A sum type with a reference to a struct that holds the sum type, made
// first for a function's parameter, leaves the struct its whole layout.
type Tree = Empty | &Node

struct Empty {}

struct Node {
	value int
	left  Tree
	right Tree
}

fn size(t Tree) int {
	return match t {
		Empty { 0 }
		&Node { 1 + size(t.left) + size(t.right) }
	}
}

fn main() {
	leaf := &Node{30, Empty{}, Empty{}}
	other := &Node{20, Empty{}, Empty{}}
	tree := &Node{10, leaf, other}
	println(sizeof(Node) == 2 * sizeof(Tree) + 8)
	println(tree.left is &Node)
	println(size(tree))
}

// { dg-do run }
// { dg-output-file "sum-recursive-layout-1.out" }
