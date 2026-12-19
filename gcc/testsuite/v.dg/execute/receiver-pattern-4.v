// { dg-options "-fv-strictly-conforming" }
// The official compiler takes the first of two methods of a name for
// the same structured receiver pattern.
struct Expect[T] {
	value T
}

fn (e Expect[[]T]) twice() string {
	return 'first'
}

fn (e Expect[[]U]) twice() string {
	return 'second'
}

fn main() {
	println(Expect[[]int]{}.twice())
}

// { dg-output-file "receiver-pattern-4.out" }
