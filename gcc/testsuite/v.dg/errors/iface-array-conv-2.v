// An array of values does not pass as a `mut` array of interfaces, nor
// does a fixed array append its elements to one, as with the official
// compiler.
module main

interface Point {
	x() int
}

struct SP {
	v int
}

fn (s SP) x() int {
	return s.v
}

fn bump(mut ps []Point) {
	ps << SP{100}
}

fn main() {
	mut s := [SP{1}]
	bump(mut s) // { dg-error "cannot use '\\\[\\\]SP' as 'mut \\\[\\\]Point' argument" }
	f := [SP{7}, SP{8}]!
	mut q := []Point{}
	q << f // { dg-error "'\\\[2\\\]SP' does not implement interface 'Point'" }
	println(q.len)
}
