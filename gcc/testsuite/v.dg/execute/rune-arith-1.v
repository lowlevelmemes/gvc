// As with the official compiler, a rune with an int or an integer of at
// most 32 bits is a rune, and with i64 or u64 that type.
module main

fn main() {
	r := rune(67)
	i := 3
	c := r + i
	println(typeof(c).name)
	println(c)
	println(typeof(i + r).name)
	println(typeof(r + u8(1)).name)
	println(typeof(r + i32(1)).name)
	println(typeof(r + i16(1)).name)
	println(typeof(r + u64(1)).name)
	println(typeof(r + i64(1)).name)
}

// { dg-do run }
// { dg-output "rune(\r\n|\n|\r)F(\r\n|\n|\r)rune(\r\n|\n|\r)rune(\r\n|\n|\r)rune(\r\n|\n|\r)rune(\r\n|\n|\r)u64(\r\n|\n|\r)i64" }
