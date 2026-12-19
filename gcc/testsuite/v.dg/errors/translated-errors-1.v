@[translated]
module main

// A translated file keeps the refusal of literal shift counts of the
// width of C's int or more, and needs an unsafe block of its own for
// references into fixed arrays on the stack, as with the official
// compiler.

fn main() {
	x := int(1)
	println(x << 40) // { dg-error "shift count for type .int. too large" }
	println(1 << 40)
	fixed := [1, 2, 3]!
	p := &fixed[1] // { dg-error "cannot reference fixed array .fixed." }
	q := unsafe { &fixed[2] }
	println(*p + *q)
}
