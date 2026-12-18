// As with the official compiler, a constant declared with an integer
// literal is a literal next to an integer narrower than 32 bits: it keeps
// that integer's type where it fits, and makes it an operation of ints
// where not; a u32 or wider integer keeps its type.
module main

const small_three = 3
const small_big = 300
const small_negative = -3

fn main() {
	u := u8(255)
	println(u + small_three)
	println(typeof(u + small_three).name)
	println(u + small_big)
	println(typeof(u + small_big).name)
	println(u - small_negative)
	w := u32(1)
	println(w + small_negative)
	println(typeof(w + small_negative).name)
}

// { dg-do run }
// { dg-output "2(\r\n|\n|\r)u8(\r\n|\n|\r)555(\r\n|\n|\r)int(\r\n|\n|\r)258(\r\n|\n|\r)4294967294(\r\n|\n|\r)u32" }
