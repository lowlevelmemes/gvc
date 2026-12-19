// With -fv-strictly-conforming, a method with a reference receiver of an
// instance of a generic struct that can change is taken as a value as the
// official compiler takes it, referring to the variable.
// { dg-options "-fv-strictly-conforming" }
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
	get := box.get
	box = Box[int]{
		value: 7
	}
	println(get())
}

// { dg-output-file "bound-method-generic-3.out" }
