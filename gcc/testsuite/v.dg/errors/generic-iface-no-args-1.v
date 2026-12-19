// Nothing with a method whose result is of a type parameter implements a
// generic interface used without type arguments, as with the official
// compiler, so there is nothing to call it on.
interface Store[T] {
	len() int
	first() T
}

struct IntStore {
mut:
	items []int
}

fn (s IntStore) first() int {
	return s.items[0]
}

fn (s IntStore) len() int {
	return s.items.len
}

struct Registry {
mut:
	data map[string]Store
}

fn main() {
	mut r := Registry{}
	r.data['int'] = IntStore{[5]} // { dg-error "method .first. has a different return type" }
	x := r.data['int'].first() // { dg-message "calling method .first. of generic interface .Store. used without type arguments" }
	println(x)
	println(r.data['int'].len())
}
