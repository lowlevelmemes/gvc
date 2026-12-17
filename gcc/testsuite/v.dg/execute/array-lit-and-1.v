// As V's documentation has it, `&&` separated by whitespace from an empty
// array literal is a logical AND, `&` separated on both sides a binary
// one, and an empty array literal takes its element type from the other
// operand, also of `in`.
module main

struct Ref {
	n int
}

fn main() {
	a := []int{}
	flag := true
	println(a == [] && flag)
	println(a != [] && flag)
	println(a == []&& flag)
	println(1 in [] && flag)
	println(1 !in [] && flag)
	println(1 in [1, 2] && flag)
	refs := []&&Ref{}
	println(refs.len)
	r := []&Ref{}
	println(r.len)
}

// { dg-do run }
// { dg-output-file "array-lit-and-1.out" }
