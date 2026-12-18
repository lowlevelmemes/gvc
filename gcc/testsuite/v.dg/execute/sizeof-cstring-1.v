// As with the official compiler, sizeof(c'...') is the size of the bytes
// of the C string, its terminating zero included.
module main

fn main() {
	println(sizeof(c'hello'))
	println(sizeof(c''))
}

// { dg-do run }
// { dg-output "6(\r\n|\n|\r)1" }
