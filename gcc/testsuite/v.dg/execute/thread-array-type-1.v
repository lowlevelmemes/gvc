// The threads of functions that return arrays and fixed arrays.
fn ids(base u32) [3]u32 {
	return [base, base + 1, base + 2]!
}

fn list(n int) []int {
	return []int{len: n, init: index}
}

fn main() {
	mut fixed := []thread [3]u32{}
	fixed << spawn ids(1)
	fixed << spawn ids(10)
	println(fixed.wait())
	mut dynamic := []thread []int{}
	dynamic << spawn list(2)
	dynamic << spawn list(3)
	println(dynamic.wait())
	println(typeof(fixed).name)
	println(typeof(dynamic).name)
}

// { dg-output-file "thread-array-type-1.out" }
