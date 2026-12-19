// As with the official compiler, only the first element of an array
// literal of references may be a value of the type that they refer to.

struct S {
	v int
}

fn refs(n int) []&S {
	s := S{
		v: n
	}
	return [s, S{ v: n + 1 }] // { dg-error "cannot have non-pointer of type .S. in a pointer array" }
}

fn main() {
	println(refs(1).len)
}
