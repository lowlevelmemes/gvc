// The header of a C for loop may have the blocks of `unsafe`, `if` and
// `match` expressions, which are not the body of the loop.
struct Node {
	n    int
	next &Node = unsafe { nil }
}

fn main() {
	b := &Node{
		n: 2
	}
	a := &Node{
		n:    1
		next: b
	}
	for r := unsafe { a }; !isnil(r); r = r.next {
		println(r.n)
	}
	for k := match a.n { 1 { 7 } else { 8 } }; k < 9; k++ {
		println(k)
	}
	for i := if a.n == 1 { 3 } else { 4 }; i < 5; i++ {
		println(i)
	}
}

// { dg-output-file "for-c-blocks-1.out" }
