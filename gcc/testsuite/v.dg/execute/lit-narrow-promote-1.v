// As with the official compiler, an integer literal that the narrower
// integer of the other operand cannot hold makes the operation one of
// ints; one that it holds keeps its type.
module main

fn main() {
	a := 300 + u8(120)
	println(typeof(a).name)
	println(a)
	b := 5 + u8(120)
	println(typeof(b).name)
	println(u8(200) + 100)
	println(typeof(u8(5) * 1000).name)
	z := i8(1)
	println(z - 200)
	mut x := u8(1)
	x += 300
	println(x)
}

// { dg-do run }
// { dg-output "int(\r\n|\n|\r)420(\r\n|\n|\r)u8(\r\n|\n|\r)44(\r\n|\n|\r)int(\r\n|\n|\r)-199(\r\n|\n|\r)45" }
