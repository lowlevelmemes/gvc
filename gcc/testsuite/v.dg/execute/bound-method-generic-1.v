// As with the official compiler, a method with a reference receiver of an
// instance of a generic struct that cannot change is taken as a value.
struct Box[T] {
	value T
}

fn (b &Box[T]) get() T {
	return b.value
}

fn main() {
	box := Box[int]{
		value: 42
	}
	get := box.get
	println(get())
	sbox := Box[string]{
		value: 'hi'
	}
	sget := sbox.get
	println(sget())
}

// { dg-output-file "bound-method-generic-1.out" }
