// As V's documentation has it, >> of a negative i128 by all of its bits
// or more gives -1, and of other integers 0.
module main

fn main() {
	over := 200
	println(i128(-1) >> over)
	full := 128
	println(i128(-5) >> full)
	println(i128(5) >> over)
	println(i64(-8) >> over)
}

// { dg-do run }
// { dg-output "-1(\r\n|\n|\r)-1(\r\n|\n|\r)0(\r\n|\n|\r)0" }
