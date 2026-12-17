module nvmod

pub type Shape = Circle(f64) | Square(f64) | Nothing

pub type Choice[T] = Value(T) | Empty

pub fn unit() Shape {
	return Shape.Circle(1.0)
}
