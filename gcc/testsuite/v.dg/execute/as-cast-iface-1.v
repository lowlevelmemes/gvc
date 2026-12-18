// A failed `as` cast of an interface value names the type that it holds,
// with its module, as V does.
interface Shape {}

struct Square {}

struct Circle {}

fn main() {
	defer {
		if m := recover() {
			println(m)
		}
	}
	s := Shape(Circle{})
	_ := s as &Square
}

// { dg-do run }
// { dg-output-file "as-cast-iface-1.out" }
