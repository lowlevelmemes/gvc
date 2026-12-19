// As with the official compiler, an option of a sum, or of a reference to
// one, cast with `as` to the sum or to one of its variants, gives what it
// holds.
type Shape = Circle | Square

struct Circle {
	r int
}

struct Square {
	s int
}

struct Holder {
	shape  ?&Shape
	direct ?Shape
}

fn main() {
	sh := Shape(Circle{3})
	h := Holder{
		shape:  &sh
		direct: Shape(Square{4})
	}
	println(h.shape as Shape)
	println((h.shape as Circle).r)
	println((h.direct as Square).s)
	println(h.direct as Shape)
}

// { dg-output-file "opt-sum-as-1.out" }
