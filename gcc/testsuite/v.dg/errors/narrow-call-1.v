// As with the official compiler, a narrowed value given the value of a
// call that is not passed it as a `mut` argument is no longer narrowed.
type Val = int | string

fn five() Val {
	return 5
}

fn main() {
	mut y := Val(1)
	if mut y is int {
		y = five()
		println(y + 1) // { dg-error "invalid operands" }
	}
}
