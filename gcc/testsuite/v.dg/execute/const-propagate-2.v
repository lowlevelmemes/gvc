// A failed ! in the initializer of a constant panics as the program starts.
// { dg-shouldfail "panic" }
// { dg-output "V panic: bad input" }
module main

fn parse(s string) !int {
	return error('bad input')
}

const broken = parse('x')!

fn main() {
	println(broken)
}
