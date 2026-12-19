// As with the official compiler, an array literal without `!` of another
// length than the fixed array that is expected is an array, which does not
// pass as one, and a fixed array literal is of its own length.
fn take(a [3]int) int {
	return a[0] + a[2]
}

fn main() {
	mut a := [3]int{}
	a = [1, 2] // { dg-error "cannot use" }
	_ = take([4, 5, 6, 7]) // { dg-error "cannot use" }
	a = [1, 2]! // { dg-error "cannot use" }
	a = [7, 8, 9]!
	_ = take([4, 5, 6]!)
	_ = take([4, 5, 6])
	_ = a
}
