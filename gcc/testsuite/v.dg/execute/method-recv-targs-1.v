// As with the official compiler, a method of a generic struct may be given
// the type arguments of its receiver as well as its own: before them, or
// in its own list, which repeats a type parameter of its receiver.
struct Box[T] {
	item T
}

fn (b Box[T]) own[T]() T {
	return b.item
}

fn (b Box[T]) pair[T, U](u U) string {
	return '${b.item}:${u}'
}

fn (b Box[T]) with[S](s S) string {
	return '${b.item}/${s}'
}

fn main() {
	b := Box[int]{
		item: 3
	}
	println(b.own())
	println(b.own[int]())
	println(b.pair('x'))
	println(b.pair[int, string]('x'))
	println(b.pair[int, bool](true))
	println(b.with[f64](1.5))
	println(b.with[int, f64](2.5))
}

// { dg-output-file "method-recv-targs-1.out" }
