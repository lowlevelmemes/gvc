// Calling a method of a generic interface used without type arguments, whose
// type parameters neither its arguments nor what is expected give, is not
// supported: the official compiler calls that of each type that the interface
// holds with its own types.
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
	r.data['int'] = IntStore{[5]}
	x := r.data['int'].first() // { dg-message "calling method .first. of generic interface .Store. used without type arguments" }
	println(x)
	println(r.data['int'].len())
}
