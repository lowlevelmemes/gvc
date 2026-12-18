// In a translated file, an enum written Enum{} is zero, as in C, as with
// the official compiler, rather than its first value.
@[translated]
module main

enum Mode {
	first = 7
	second
}

fn main() {
	m := Mode{}
	println(int(m))
}

// { dg-do run }
// { dg-output "0" }
