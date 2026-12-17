// -Wno-shadow disables the shadowing warnings that are on by default.
// { dg-options "-Wno-shadow" }
const limit = 5

fn main() {
	limit := 2
	println := 3
	eprintln((limit + println).str())
}
