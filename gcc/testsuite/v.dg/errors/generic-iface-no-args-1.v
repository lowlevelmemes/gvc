// Calling a method of a generic interface used without type arguments,
// whose signature has a type parameter, is not supported: the official
// compiler calls that of each type that the interface holds with its own
// types.
interface Store[T] {
	len() int
mut:
	add(value T)
}

struct IntStore {
mut:
	items []int
}

fn (mut s IntStore) add(value int) {
	s.items << value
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
	r.data['int'] = IntStore{}
	r.data['int'].add(5) // { dg-message "calling method .add. of generic interface .Store. used without type arguments" }
	println(r.data['int'].len())
}
