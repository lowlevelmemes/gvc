// As with the official compiler, a struct literal is no mut argument.
module main

struct P {
mut:
	x int
}

fn bump(mut p P) int {
	p.x++
	return p.x
}

fn main() {
	println(bump(mut P{ x: 3 })) // { dg-error "cannot pass a struct initialization as 'mut'" }
}
