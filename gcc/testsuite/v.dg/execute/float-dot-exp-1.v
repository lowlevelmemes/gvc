// As with the official compiler, `1.e-6` is a float literal.
module main

fn main() {
	println(1.e-6)
	println(2.E3 + 1)
	println(5.e+1)
}

// { dg-do run }
// { dg-output "1e-06(\r\n|\n|\r)2001.0(\r\n|\n|\r)50.0" }
