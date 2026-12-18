// As with the official compiler, arithmetic of float literals folds as a
// whole, which then converts to an f32 it meets.
module main

fn main() {
	q := f32(1.3)
	println(q == 1.2 + 0.1)
	println(1.2 + 0.1 == q)
	println(q == 2.6 / 2)
	println(f32(2.4) == 1.2 * 2)
	println(f32(-1.2) == -(0.6 + 0.6))
	p := f32(1.2)
	println(p == (1.2))
	mut x := f32(0)
	x = 1.2 + 0.1
	println(x == q)
	println(typeof(1.2 + 0.1).name)
}

// { dg-do run }
// { dg-output "true(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)f64" }
