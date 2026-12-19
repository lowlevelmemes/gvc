// As with the official compiler, a struct literal may not be a `mut`
// argument where the parameter's type involves no type parameter, as in
// a method of a concrete instance of a generic type, and the hint names
// the type of the literal.
struct Node[T] {
mut:
	data T
}

struct List[T] {
mut:
	items []T
}

fn (mut l List[int]) push(mut node Node[int]) {
	l.items << node.data
}

struct A {
mut:
	x int
}

fn bump(mut a &A) {
	a.x++
}

fn main() {
	mut l := List[int]{}
	l.push(mut Node[int]{ data: 3 }) // { dg-error "cannot pass a struct initialization as .mut." }
	bump(mut A{ x: 4 }) // { dg-error "mut var := A......." }
	println(l.items)
}
