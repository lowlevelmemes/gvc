// { dg-do compile }
// As with the official compiler, an anonymous struct in a generic struct does
// not know the type parameters of it.

struct Pair[T] {
	inner struct { // { dg-error "cannot use type parameters" }
		a T
	}
}

fn main() {
	p := Pair[u8]{}
	println(p)
}
