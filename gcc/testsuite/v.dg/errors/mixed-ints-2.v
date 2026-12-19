// V's documentation promotes only integers that fit into the other type.
fn main() {
	a := u64(5)
	b := i64(3)
	println(a * b) // { dg-error "mismatched types" }
	println(i32(1) + u32(2)) // { dg-error "mismatched types" }
	println(u8(1) + i16(2))
}
