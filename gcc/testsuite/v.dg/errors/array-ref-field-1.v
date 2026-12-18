// A reference to an array is no struct field, as with the official
// compiler.
module main

struct Holder {
	a &[]int // { dg-error "V arrays are already references behind the scenes" }
	b &&[]int
}

fn main() {
}
