// As with the official compiler, a place that a call gives is taken once
// for each store into it, also where the value that is stored grows the
// array that it gives.
struct Calls {
mut:
	base int
}

fn base(mut values []int, mut calls Calls) &[]int {
	calls.base++
	return &values
}

fn grow(mut values []int) int {
	values << 9
	return 42
}

fn main() {
	mut values := [1, 2, 3]
	mut calls := Calls{}
	(*base(mut values, mut calls))[0] = 7
	println('${calls.base} ${values}')
	(*base(mut values, mut calls))[1] += 5
	println('${calls.base} ${values}')
	(*base(mut values, mut calls))[2] = grow(mut values)
	println('${calls.base} ${values}')
}

// { dg-output-file "place-call-once-1.out" }
