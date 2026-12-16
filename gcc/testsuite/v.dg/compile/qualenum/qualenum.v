module qualenum

pub enum Color {
	red
	green
}

pub struct Point {
	x int
}

pub fn Point.origin() Point {
	return Point{}
}
