// ?T{} is none, as V's documentation has it, but for a generic T that is
// no struct, which gives the zero value of T, as with the official
// compiler.
module main

struct P {
	x int
}

fn def[T]() ?T {
	mut opt := ?T{}
	return opt
}

fn main() {
	println(def[int]())
	println(def[string]())
	println(def[P]())
	println(def[[]int]())
	println(def[f64]())
	a := ?[3]u8{}
	println(a == none)
	b := ?[]int{}
	println(b == none)
	c := ?P{}
	println(c == none)
	d := ?int{}
	println(d == none)
}

// { dg-do run }
// { dg-output-file "option-empty-literal-1.out" }
