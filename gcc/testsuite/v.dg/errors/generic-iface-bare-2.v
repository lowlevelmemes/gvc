// Elsewhere, a generic interface needs its type arguments, and a method whose
// result is of a type parameter implements no method of one without them.
// { dg-do compile }
interface Store[T] {
	len() int
}

interface Getter[T] {
	first() T
}

struct IntStore {
	items []int
}

fn (s IntStore) first() int {
	return s.items[0]
}

fn (s IntStore) len() int {
	return s.items.len
}

struct Reg {
	one Store // { dg-error "generic interface .Store. needs type arguments here" }
}

struct Opt {
	one ?Store // { dg-error "generic interface .Store. needs type arguments here" }
}

fn take(s Store) int { // { dg-error "generic interface .Store. needs type arguments here" }
	return 1
}

fn main() {
	a := []Store{} // { dg-error "generic interface .Store. needs type arguments here" }
	b := Store(IntStore{[5]}) // { dg-error "generic interface .Store. needs type arguments here" }
	mut m := map[string]Getter{}
	m['a'] = IntStore{[5]} // { dg-error "method .first. has a different return type" }
	println(m.len)
}
