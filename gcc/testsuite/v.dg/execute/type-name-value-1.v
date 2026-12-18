// A global named like a builtin type, as the deprecated `byte`, is the
// global, as with the official compiler.
__global byte int

fn bump() {
	byte = 8
	byte += 2
}

fn main() {
	bump()
	println(byte)
	println(sizeof(byte) == sizeof(int))
}

// { dg-do run }
// { dg-output "10(\r\n|\n|\r)true" }
