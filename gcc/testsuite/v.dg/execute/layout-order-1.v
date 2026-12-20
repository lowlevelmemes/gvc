// The size of a type does not depend on which type is used first: a struct that
// only refers to a sum, an option, a tuple or an array that holds it.
// { dg-do run }
// { dg-output-file "layout-order-1.out" }

struct Empty {}

struct Node {
	value int
	left  &Tree
	right &Tree
}

type Tree = Empty | Node

struct Link {
	value int
	next  ?&Chain
	all   &[2]Chain       = unsafe { nil }
	show  fn (Chain) ?Link = unsafe { nil }
	pair  fn () (Chain, int) = unsafe { nil }
}

type Chain = int | Link

struct Held {
	a int
	b shared Holder
	c shared Holder
}

struct Holder {
mut:
	x [3]int
	h []Held
}

fn first() string {
	return '${sizeof(Node)} ${sizeof(Link)} ${sizeof(Held)}'
}

fn main() {
	println(first())
	println('${sizeof(Tree)} ${sizeof(Chain)} ${sizeof(Holder)} ${sizeof(?Chain)} ${sizeof([2]Tree)}')
	before := [u64(0x1111111111111111), 0x2222222222222222]!
	e := Tree(Empty{})
	l := Tree(Node{1, &e, &e})
	t := Tree(Node{2, &l, &e})
	after := [u64(0x3333333333333333), 0x4444444444444444]!
	if t is Node {
		x := t.left
		if x is Node {
			println(x.value)
		}
	}
	leaf := Chain(9)
	link := Chain(Link{
		value: 4
		next:  &leaf
	})
	if link is Link {
		next := link.next or { panic('missing') }
		println('${link.value} ${*next}')
	}
	println(before[0] == 0x1111111111111111 && before[1] == 0x2222222222222222)
	println(after[0] == 0x3333333333333333 && after[1] == 0x4444444444444444)
}
