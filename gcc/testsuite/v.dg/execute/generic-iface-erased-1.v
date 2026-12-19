// { dg-do run }
// A generic interface used without type arguments holds values of all its
// instances, whose methods are called with the types that the arguments give,
// as with the official compiler.

struct Position {
	x f64
}

struct Velocity {
	v int
}

interface ComponentStore[T] {
	len() int
mut:
	add(id int, value T) int
}

struct Store[T] {
mut:
	items []T
}

fn (mut s Store[T]) add(id int, value T) int {
	s.items << value
	return id + s.items.len
}

fn (s &Store[T]) len() int {
	return s.items.len
}

struct Registry {
mut:
	data map[string]ComponentStore
}

fn (mut r Registry) create[T]() {
	if T.name in r.data {
		return
	}
	r.data[T.name] = Store[T]{}
}

fn (mut r Registry) put[T](id int, value T) int {
	r.create[T]()
	return r.data[T.name].add(id, value)
}

fn (mut r Registry) count[T]() int {
	return r.data[T.name].len()
}

fn main() {
	mut r := Registry{}
	println(r.put(1, Position{10}))
	println(r.put(1, Position{11}))
	println(r.put(5, Velocity{3}))
	println(r.count[Position]())
	println(r.count[Velocity]())
	println(r.data.len)
}

// { dg-output-file "generic-iface-erased-1.out" }
