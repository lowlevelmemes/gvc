// { dg-output-file "int128-mixed-1.out" }
// A 128-bit operand takes a narrower one, widened by its own sign.
fn main() {
	println(u128(0) + i64(-1))
	println(i128(5) + u64(1))
	println(u128(3) * u8(2))
	println(i128(-3) + i32(1))
	println(typeof(u128(1) + u64(1)).name)
	println(typeof(i128(1) + u64(1)).name)
	println(typeof(i128(1) + i8(1)).name)
	println(u128(0) + i64(-1) == u128(-1))
	println(i64(-2) + i128(1))
}
