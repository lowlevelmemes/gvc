// As with the official compiler, `pub` or `mut` before a map type,
// `map[K]V`, is the name of the field, not its access modifier.
struct A {
	pub map[string]int
}

struct B {
	mut map[string]int
}

struct C {
	pub mut map[string]int
}

fn main() {
	a := A{
		pub: {
			'a': 1
		}
	}
	b := B{
		mut: {
			'b': 2
		}
	}
	c := C{
		mut: {
			'c': 3
		}
	}
	println(a.pub)
	println(b.mut)
	println(c.mut)
	$for f in C.fields {
		println('${f.name} ${f.is_pub} ${f.is_mut}')
	}
}

// { dg-output-file "field-keyword-map-1.out" }
