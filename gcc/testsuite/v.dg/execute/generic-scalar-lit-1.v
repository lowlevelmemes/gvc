// As with the official compiler, T{x} of a type parameter that is a
// number or a bool is x converted to it, a bool true for a non-zero
// number, and T{} its zero value.
fn func[I]() I {
	return I{0}
}

fn two[I]() I {
	return I{2}
}

fn zero[I]() I {
	return I{}
}

fn main() {
	println(func[f64]())
	println(func[int]())
	println(func[bool]())
	println(two[u8]())
	println(two[bool]())
	println(two[f32]())
	println(zero[i64]())
}

// { dg-output-file "generic-scalar-lit-1.out" }
