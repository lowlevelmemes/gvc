// Where a generic interface may go without its type arguments: as the values
// of maps and arrays in types, as a result and as a variant of a sum.
// { dg-do run }
// { dg-output-file "generic-iface-bare-1.out" }
interface Store[T] {
	len() int
mut:
	put(x T)
}

struct IntStore {
mut:
	items []int
}

fn (s IntStore) len() int { return s.items.len }

fn (mut s IntStore) put(x int) { s.items << x }

type Any = Store | int

struct Reg {
mut:
	all  []Store
	data map[string]Store
}

fn make() Store {
	return IntStore{[5]}
}

fn main() {
	println(make().len())
	mut r := Reg{}
	r.all << IntStore{[5, 6]}
	println(r.all[0].len())
	r.data['a'] = IntStore{[7]}
	r.data['a'].put(8)
	v := r.data['a'] or { return }
	if v is IntStore {
		println(v.items)
	}
	match v {
		IntStore { println('int') }
		else { println('other') }
	}
	println(Any(3))
}
