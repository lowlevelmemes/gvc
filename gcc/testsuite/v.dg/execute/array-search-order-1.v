// { dg-do run }
// { dg-output-file "array-search-order-1.out" }

interface Shape {}

struct Square {
	side int
}

fn values(mut calls []string, v []int) []int {
	calls << 'values'
	return v
}

fn needle(mut calls []string, n int) int {
	calls << 'needle'
	return n
}

fn shapes(mut calls []string, v []Shape) []Shape {
	calls << 'shapes'
	return v
}

fn square(mut calls []string, s int) Square {
	calls << 'square'
	return Square{s}
}

fn main() {
	// The array first, then what is looked for in it.
	mut calls := []string{}
	println(values(mut calls, [1, 2, 3]).contains(needle(mut calls, 2)))
	println(calls)
	calls.clear()
	println(values(mut calls, [1, 2, 3, 2]).index(needle(mut calls, 2)))
	println(calls)
	calls.clear()
	println(values(mut calls, [1, 2, 3, 2]).last_index(needle(mut calls, 2)))
	println(calls)
	calls.clear()
	s := [Shape(Square{1}), Square{2}]
	println(shapes(mut calls, s).contains(square(mut calls, 2)))
	println(calls)
	calls.clear()
	// While `in` looks for it first.
	println(needle(mut calls, 3) in values(mut calls, [1, 2, 3]))
	println(calls)
}
