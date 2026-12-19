// { dg-do run }
// { dg-shouldfail "panic" }
// What the interface holds has to take the types of the arguments.

interface ComponentStore[T] {
mut:
	add(value T)
}

struct Store[T] {
mut:
	items []T
}

fn (mut s Store[T]) add(value T) {
	s.items << value
}

fn main() {
	mut data := map[string]ComponentStore{}
	data['a'] = Store[int]{}
	data['a'].add('text')
}

// { dg-output "V panic: cannot cast .Store.int.. to interface .ComponentStore.string.." }
