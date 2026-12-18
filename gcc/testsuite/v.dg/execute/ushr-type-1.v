// As with the official compiler, `>>>` gives the unsigned type of the
// width of a signed operand, reads a literal as an i32, and `>>>=` keeps
// the type of what it changes.
module main

fn main() {
	a := int(-5)
	println(typeof(a >>> 1).name)
	println(a >>> 1)
	b := i8(-5)
	println(typeof(b >>> 1).name)
	println(b >>> 1)
	c := i32(-5)
	println(typeof(c >>> 1).name)
	println(c >>> 1)
	mut d := i16(-8)
	d >>>= 1
	println(typeof(d).name)
	println(d)
	println(-5 >>> 1)
}

// { dg-do run }
// { dg-output "u64(\r\n|\n|\r)9223372036854775805(\r\n|\n|\r)u8(\r\n|\n|\r)125(\r\n|\n|\r)u32(\r\n|\n|\r)2147483645(\r\n|\n|\r)i16(\r\n|\n|\r)32764(\r\n|\n|\r)2147483645" }
