// As with the official compiler, a constant of a number passes to a
// reference parameter, by a reference to a copy of it.
module main

const nine = 9

const half = 0.5

fn bump(n &int) int {
	return *n + 1
}

fn twice(f &f64) f64 {
	return *f * 2
}

fn main() {
	println(bump(nine))
	println(twice(half))
}

// { dg-do run }
// { dg-output "10(\r\n|\n|\r)1.0" }
