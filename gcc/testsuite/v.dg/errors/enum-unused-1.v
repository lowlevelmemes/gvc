// The values of an enum that nothing uses are checked too.
// { dg-do compile }
fn three() int {
	return 3
}

enum Unused {
	a = three() // { dg-error "enum value must be a compile-time constant" }
}

fn main() {
	println(three())
}
