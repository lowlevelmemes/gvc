// The type arguments given for the receiver of a method must be its own.
struct Box[T] {
	item T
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
	println(b.pair[string, string]('x')) // { dg-error "is not .int." }
	println(b.with[f64, f64](2.5)) // { dg-error "is not .int." }
}
