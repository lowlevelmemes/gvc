// The explicit type arguments of a generic call are no option or result
// types, as with the official V compiler, while an inferred one may be.
module main

fn gen[T](x T) T {
	return x
}

fn main() {
	_ = gen[?int](?int(none)) // { dg-error "cannot use Option type name as concrete type" }
	_ = gen[!int](1) // { dg-error "cannot use Option type name as concrete type" }
	x := ?int(none)
	_ = gen(x)
}
