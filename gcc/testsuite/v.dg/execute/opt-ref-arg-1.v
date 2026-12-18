// As with the official compiler, a value passed to an option of a
// reference to it is passed by reference, as is the value of an unsafe
// block or an if passed to a reference; a local that a callee keeps the
// reference of lives on the heap.
module main

struct Node {
mut:
	value int
}

struct Keep {
mut:
	n ?&Node
}

fn (mut k Keep) keep(n ?&Node) {
	k.n = n
}

fn fill(mut k Keep) {
	n := Node{42}
	k.keep(n)
}

fn clobber() int {
	a := [64]int{init: index}
	return a[63]
}

fn show(n ?&Node) {
	if x := n {
		println(x.value)
	}
}

fn mk(v int) Node {
	return Node{v}
}

fn value(n &Node) int {
	return n.value
}

fn main() {
	mut k := Keep{}
	fill(mut k)
	clobber()
	show(k.n)
	n := Node{7}
	show(n)
	cond := true
	println(value(unsafe { mk(2) }))
	println(value(if cond { mk(3) } else { mk(4) }))
}

// { dg-do run }
// { dg-output "42(\r\n|\n|\r)7(\r\n|\n|\r)2(\r\n|\n|\r)3" }
