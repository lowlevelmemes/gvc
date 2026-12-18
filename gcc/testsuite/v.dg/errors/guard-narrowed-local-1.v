// A local option that `!= none` narrows is no option any more, which an if
// guard unwraps, as with the official compiler.
module main

fn main() {
	x := ?string('opt')
	if x != none {
		if v := x { // { dg-error "if guard expression must be an option" }
			println(v)
		}
	}
}
