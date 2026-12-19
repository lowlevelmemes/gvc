// A method with a reference receiver of a variable that can change is
// not taken as a value outside unsafe, also for an instance of a generic
// struct, which the official compiler takes: the value could outlive the
// variable that it refers to.
struct Box[T] {
	value T
}

fn (b &Box[T]) get() T {
	return b.value
}

fn main() {
	mut box := Box[int]{
		value: 42
	}
	get := box.get // { dg-error "cannot be used as a value outside" }
	box = Box[int]{
		value: 7
	}
	println(get())
}
