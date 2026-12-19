// As with the official compiler, a struct literal may be a `mut` argument
// where the parameter's type involves a type parameter, of the function or
// of its receiver, as Node[T], or is an interface.
interface Shape {
	size() int
mut:
	grow()
}

struct Square {
mut:
	n int
}

fn (mut s Square) grow() {
	s.n++
}

fn (s Square) size() int {
	return s.n * s.n
}

fn bump(mut s Shape) int {
	s.grow()
	return s.size()
}

struct Node[T] {
mut:
	data T
}

struct List[T] {
mut:
	items []T
}

fn (mut l List[T]) push(mut node Node[T]) {
	l.items << node.data
}

fn main() {
	println(bump(mut Square{2}))
	mut l := List[string]{}
	l.push(mut Node{ data: 'zero' })
	l.push(mut Node[string]{ data: 'one' })
	println(l.items)
}

// { dg-output-file "mut-generic-lit-3.out" }
