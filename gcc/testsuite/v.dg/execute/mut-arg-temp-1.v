// As with the official compiler, a mut argument may be an array literal or
// what a call gives, a value of its own.
module main

struct P {
mut:
	x int
}

fn fill(mut a []u8) int {
	a[0] = 7
	return a.len
}

fn bump(mut p P) int {
	p.x++
	return p.x
}

fn mk() []u8 {
	return [u8(1), 2]
}

fn main() {
	println(fill(mut []u8{len: 4}))
	println(fill(mut [u8(1), 2, 3]))
	println(fill(mut mk()))
}

// { dg-output-file "mut-arg-temp-1.out" }
