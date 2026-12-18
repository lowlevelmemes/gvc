// As V's documentation has it, arithmetic on integer literals and on the
// constants declared with them is integer arithmetic, also where the result
// is assigned to a float.
const size = 64

fn main() {
	mut f := f32(0)
	f = size / 5
	println(f)
	f = size % 5
	println(f)
	f = 7 / 2
	println(f)
	f = (2 + 3) * 4
	println(f)
	mut g := 0.0
	g = 1 + 0.5
	println(g)
}

// { dg-do run }
// { dg-output-file "int-lit-float-1.out" }
