// As with the official compiler, integers of mixed signedness compare by
// their values: a negative one is less than any unsigned one.
module main

const big = u64(18446744073709551615)

fn main() {
	a := i64(-1)
	b := u64(1)
	println(a < b)
	println(a <= b)
	println(a > b)
	println(b > a)
	println(a == big)
	println(a != big)
	c := -1
	println(c < u32(1))
	e := i8(-1)
	f := u8(255)
	println(e == f)
	println(u32(1) > i32(-1))
	g := i64(9223372036854775807)
	println(g < big)
	h := i64(5)
	println(h == u64(5))
	println(h >= u64(5))
}

// { dg-do run }
// { dg-output "true(\r\n|\n|\r)true(\r\n|\n|\r)false(\r\n|\n|\r)true(\r\n|\n|\r)false(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)false(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)true" }
