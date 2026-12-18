// As with the official compiler, a literal count of a shift of the width
// of the shifted integer or more is refused, but not a constant.
module main

const wide = 64

fn main() {
	a := i64(-1) >> 70 // { dg-error "shift count for type .i64. too large \\(maximum: 63 bits\\)" }
	b := u8(1) << 8 // { dg-error "shift count for type .u8. too large \\(maximum: 7 bits\\)" }
	c := i128(1) >> 128 // { dg-error "shift count for type .i128. too large \\(maximum: 127 bits\\)" }
	d := u64(1) << wide
	e := u8(1) << 7
	println('${a} ${b} ${c} ${d} ${e}')
}
