// Two methods of a name for the same receiver pattern are duplicates.
struct Expect[T] {
	value T
}

fn (e Expect[[]T]) twice() string {
	return 'a'
}

fn (e Expect[[]U]) twice() string { // { dg-error "duplicate method" }
	return 'b'
}

fn (e Expect[[]int]) once() string {
	return 'a'
}

fn (e &Expect[[]int]) once() string { // { dg-error "duplicate method" }
	return 'b'
}

fn main() {
}
