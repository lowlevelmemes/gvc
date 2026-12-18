// char_str() of 128-bit integers writes the character of the code point
// in their low bits, as with the official compiler.
fn main() {
	println(u128(65).char_str())
	println(i128(0x263a).char_str())
	println(((u128(1) << 100) + u128(66)).char_str())
}

// { dg-do run }
// { dg-output "A(\r\n|\n|\r)☺(\r\n|\n|\r)B" }
