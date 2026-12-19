// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// As the official V compiler, with -fv-issue-compatible.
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
