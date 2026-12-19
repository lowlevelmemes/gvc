// As with the official compiler, T{a, b} of a type parameter that is an
// array is the literal of the array of a and b, converted to its elements;
// the official compiler drops the elements of a dynamic array, which gvc
// keeps.
fn decode[T]() T {
	a := T{123}
	b := T{u8(123)}
	assert a == b
	return a
}

fn pair[T]() T {
	return T{1, 2}
}

fn main() {
	println(decode[[]u8]())
	println(pair[[]f64]())
	println(pair[[2]int]())
	println(typeof(pair[[]i16]()).name)
}

// { dg-output-file "generic-array-lit-1.out" }
