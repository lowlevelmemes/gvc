// Fields named at compile time are not writable through an immutable
// value, which the official V compiler allows.
struct P {
	a []int
}

fn decode[T]() T {
	result := T{}
	$for field in T.fields {
		result.$(field.name) = [1] // { dg-error "the value is immutable" }
	}
	return result
}

fn main() {
	println(decode[P]())
}
