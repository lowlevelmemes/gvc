// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// As the official V compiler, with -fv-strictly-conforming.
struct P {
	a []int
}

fn decode[T]() T {
	result := T{}
	$for field in T.fields {
		result.$(field.name) = [1]
	}
	return result
}

fn main() {
	println(decode[P]())
}

// { dg-output-file "comptime-field-mut-3.out" }
