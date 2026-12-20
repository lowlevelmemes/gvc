// { dg-do compile }
// An operator changes none of its operands, as with the official compiler.

struct Vec {
mut:
	x int
}

fn (a Vec) + (mut b Vec) Vec { // { dg-error "argument cannot be 'mut' for operator overloading" }
	b.x = 100
	return b
}

fn (mut a Vec) - (b Vec) Vec { // { dg-error "receiver cannot be 'mut' for operator overloading" }
	a.x = 100
	return a
}

fn main() {
	println((Vec{1} + Vec{2}).x)
	println((Vec{1} - Vec{2}).x)
}
