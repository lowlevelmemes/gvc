module qualenum

pub enum Color {
	red
	green
}

pub fn (c Color) twice() int {
	return int(c) * 2
}

pub struct Point {
	x int
}

pub fn Point.origin() Point {
	return Point{}
}
