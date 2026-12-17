// Shifts and complements of literals are literals, which take the type
// that the expression gives them.
fn main() {
	mut x := u64(0)
	x |= (1 << 13)
	x |= 3 << 9
	x &= ~(1 << 2)
	x |= u64(1) << 40
	z := u32(1) | (1 << 4) | 8
	println(x)
	println(z)
}

// { dg-do run }
// { dg-output-file "literal-shift.out" }
