// As with the official compiler, `?T` of a type parameter T that is an
// option is that option: there are no options of options.
struct OptBox[T] {
	v ?T
}

struct OptMany[T] {
	arr []?T
	m   map[string]?T
}

fn (b OptBox[T]) get() ?T {
	return b.v
}

fn main() {
	empty := OptBox[?int]{}
	println(empty.v == none)
	println(empty)
	println(empty.get() == none)
	full := OptBox[?int]{
		v: 5
	}
	println(full.v or { -1 })
	println('${full}')
	println(full.get() or { -1 })
	many := OptMany[?int]{
		arr: [?int(1), none]
		m:   {
			'a': ?int(2)
		}
	}
	println('${many.arr}')
	println(many.m['a'] or { -1 })
}

// { dg-output-file "opt-generic-opt-1.out" }
