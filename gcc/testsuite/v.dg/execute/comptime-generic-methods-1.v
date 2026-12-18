// `$for m in T.methods` of an instance of a generic struct iterates the
// methods of its template, as with the official compiler.
module main

struct Box[T] {
	v T
}

fn (b Box[T]) tag() string {
	return 'box'
}

fn (b Box[T]) get() T {
	return b.v
}

struct Plain {}

fn (p Plain) tag() string {
	return 'plain'
}

fn names[T]() []string {
	mut out := []string{}
	$for m in T.methods {
		out << m.name
	}
	return out
}

fn main() {
	println(names[Box[int]]())
	println(names[Box[string]]())
	println(names[Plain]())
}

// { dg-do run }
// { dg-output-file "comptime-generic-methods-1.out" }
