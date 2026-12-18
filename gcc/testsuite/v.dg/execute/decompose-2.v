// An array with too few elements for the parameters panics.
module main

fn two(a string, b string) {
	println('${a} ${b}')
}

fn main() {
	words := ['x']
	println('start')
	two(...words)
}

// { dg-do run }
// { dg-shouldfail "decompose" }
// { dg-output "start(\r\n|\n|\r)V panic: array decompose: array has 1 element but 2 elements are needed" }
