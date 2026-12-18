// As with the official compiler, an assert of an option compared with
// none narrows nothing.
fn f(o ?int) int {
	assert o != none
	return o + 1 // { dg-error "invalid operands to ...: ..int. and .int literal." }
}

fn main() {
	println(f(1))
}
