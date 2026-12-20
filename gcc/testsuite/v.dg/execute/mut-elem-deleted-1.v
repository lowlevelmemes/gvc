// A `mut` parameter that refers to an element still refers to one of its type
// after the array dropped it.
// { dg-do run }

struct Node {
mut:
	s string
	p &int
}

fn change(mut n Node, mut a []Node) {
	a.clear()
	n.s += 'x'
	assert n.s == 'ax'
	assert *n.p == 5
}

fn drop_last(mut n Node, mut a []Node) {
	a.delete_last()
	a.delete(0)
	assert *n.p == 5
}

fn main() {
	v := 5
	mut a := [Node{'a', &v}]
	change(mut a[0], mut a)
	mut b := [Node{'a', &v}, Node{'b', &v}, Node{'c', &v}]
	drop_last(mut b[2], mut b)
	assert b.len == 1
}
