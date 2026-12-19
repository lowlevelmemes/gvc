// { dg-do compile }
// isnil refuses what no other function takes for a voidptr.
enum Kind {
	a
}

fn main() {
	println(isnil(4)) // { dg-error "cannot use 'int literal' as 'voidptr'" }
	println(isnil(1 + 2)) // { dg-error "cannot use 'int literal' as 'voidptr'" }
	println(isnil(true)) // { dg-error "cannot use 'bool' as 'voidptr'" }
	println(isnil(u8(3))) // { dg-error "cannot use 'u8' as 'voidptr'" }
	println(isnil(3.5)) // { dg-error "cannot use 'float literal' as 'voidptr'" }
	println(isnil(Kind.a)) // { dg-error "cannot use 'Kind' as 'voidptr'" }
}
