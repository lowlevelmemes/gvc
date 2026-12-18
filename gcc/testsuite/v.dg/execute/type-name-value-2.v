// A function named like a builtin type, as the deprecated `byte`, is the
// function, as with the official compiler.
fn byte(value int) int {
	return value + 1
}

fn main() {
	println(byte(8))
	println(byte(255))
}

// { dg-do run }
// { dg-output "9(\r\n|\n|\r)256" }
