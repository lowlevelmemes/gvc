// An interface value inside a struct is indented with it, and a reference
// to an alias prints as the alias's value, as with the official compiler.
module main

interface Shape {
	sides int
}

struct Square {
	sides int = 4
}

struct Holder {
	s Shape
	n int
}

struct Quad {
	x f64
	y f64
}

type Point = Quad

fn main() {
	h := Holder{
		s: Square{}
		n: 1
	}
	println(h)
	println([Shape(Square{})])
	q := Point{1, 2}
	println(&q)
	println('${&q}')
	r := &q
	println(&r)
}

// { dg-do run }
// { dg-output-file "print-iface-alias-1.out" }
