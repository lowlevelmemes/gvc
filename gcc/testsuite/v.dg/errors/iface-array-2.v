// { dg-do compile }
// An array needs a cast to be given for an interface with fields, as with the
// official compiler, and implements none that could change its length.

interface HasLen {
	len int
}

interface Grow {
mut:
	len int
}

fn size(h HasLen) int {
	return h.len
}

fn main() {
	println(size([1, 2])) // { dg-error "without a cast" }
	println(size({ // { dg-error "does not implement" }
		'a': 1
	}))
	mut a := [1]
	mut g := Grow(a) // { dg-error "does not implement" }
	g.len = 5
}
