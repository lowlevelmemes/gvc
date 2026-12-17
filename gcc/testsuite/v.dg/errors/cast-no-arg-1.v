// As with the official V compiler, a type cast needs its argument: T() is
// no zero value.
fn main() {
	x := u64() // { dg-error "type cast 'u64\\(\\)' is missing its argument" }
	println(x)
}
