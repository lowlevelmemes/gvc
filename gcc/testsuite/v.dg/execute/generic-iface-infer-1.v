// A value of a type that implements a generic interface, given for the
// interface, gives its type parameters what the signatures of its methods
// give them, as with the official compiler.
interface Gettable[T] {
	get() T
}

struct Animal[T] {
	metadata T
}

fn (a Animal[T]) get[T]() T {
	return a.metadata
}

// different struct implementing the same interface:
struct Mineral[T] {
	value T
}

fn (m Mineral[T]) get[T]() T {
	return m.value
}

////

fn extract_basic[T](xs Gettable[T]) T {
	return xs.get()
}

struct Pair {
	a int
}

fn (p Pair) get() string {
	return 'pair ${p.a}'
}

fn main() {
	a := Animal[int]{123}
	c := Mineral[int]{789}
	println(extract_basic(a))
	println(extract_basic(c))
	s := Animal[string]{'abc'}
	println(extract_basic(s))
	println(extract_basic(Pair{4}))
	println(extract_basic(&a))
}

// { dg-output-file "generic-iface-infer-1.out" }
