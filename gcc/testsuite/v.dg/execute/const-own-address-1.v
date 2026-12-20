// The elements of a constant array may refer to one another.
// { dg-do run }
// { dg-output-file "const-own-address-1.out" }

struct Node {
	n    int
	next &Node = unsafe { nil }
}

const ring = [Node{1, unsafe { &ring[1] }}, Node{2, unsafe { &ring[2] }},
	Node{3, unsafe { &ring[0] }}]!

fn main() {
	mut p := &ring[0]
	mut s := []int{}
	for _ in 0 .. 5 {
		s << p.n
		p = p.next
	}
	println(s)
	println(voidptr(ring[2].next) == voidptr(&ring[0]))
}
