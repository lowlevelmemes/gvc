// As with the official compiler, a match whose first branch gives an
// integer literal refuses a later branch that converts to a number other
// than an int or an i32.
enum Key {
	a
	b
}

fn main() {
	k := Key.b
	x := 7
	g := match k {
		.a { 8 }
		else { u8(x) } // { dg-error "not compatible with .u8." }
	}
	println(g)
}
