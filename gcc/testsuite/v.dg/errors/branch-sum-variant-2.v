// As with the official compiler, a match takes the type of its first
// branch, which a later branch that gives the sum type of a variant that
// the first gives does not change.
type Value = []int | int

fn main() {
	v := Value(3)
	c := true
	r := match c {
		true { 7 }
		else { v } // { dg-error "cannot use" }
	}
	_ = r
}
