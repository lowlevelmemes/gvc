// An array literal with too few elements for the parameters is an error,
// as with the official compiler.
module main

fn two(a string, b string) {
	println(a + b)
}

fn main() {
	two(...['x']) // { dg-error "array decompose has 1 element but 2 are needed for 'two'" }
	two(...['x', 'y'])
}
