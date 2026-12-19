// A reference to an interface value is cast to one to the C struct that the
// official compiler makes of the interface, whose first member is the object.
interface Shape {
	area() int
}

struct Square {
	n int
}

fn (s Square) area() int {
	return s.n * s.n
}

@[typedef]
struct C.Shape {
	_object voidptr
}

fn main() {
	s := &Square{3}
	shape := &Shape(s)
	unsafe {
		object := &C.Shape(shape)._object
		println(object == voidptr(s))
		println((&Square(object)).n)
	}
}

// { dg-output-file "c-iface-struct-1.out" }
