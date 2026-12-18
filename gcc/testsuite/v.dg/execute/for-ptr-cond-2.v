// In strictly conforming mode, a reference is the condition of a C for
// loop, whether it is not null, as with the official compiler.
// { dg-options "-fv-strictly-conforming" }
module main

struct Node {
	next &Node = unsafe { nil }
	v    int
}

fn main() {
	n := &Node{
		v:    1
		next: &Node{
			v: 2
		}
	}
	for c := n; c; c = c.next {
		println(c.v)
	}
}

// { dg-do run }
// { dg-output "1(\r\n|\n|\r)2" }
