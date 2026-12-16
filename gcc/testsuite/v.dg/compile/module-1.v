// A library module compiles to an object file of its own.
module shapes

pub struct Rect {
pub:
	w int
	h int
}

pub fn (r Rect) area() int {
	return r.w * r.h
}

pub fn new_square(side int) Rect {
	return Rect{side, side}
}

// { dg-final { scan-assembler "shapes__Rect__area" } }
// { dg-final { scan-assembler "shapes__new_square" } }
