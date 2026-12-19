// The branches of an `if` that an index changes must be mutable.
fn main() {
	a := [1, 2, 3]
	mut b := [4, 5, 6]
	c := true
	(if c { a } else { b })[0] = 999 // { dg-error "immutable" }
	b[0] = 1
	println(a)
}
