// As with the official compiler, an alias has the static methods of the
// type that it names.
struct Point {
	x int
}

fn Point.origin() Point {
	return Point{7}
}

type Spot = Point

fn main() {
	println(Spot.origin().x)
}

// { dg-do run }
// { dg-output "7" }
