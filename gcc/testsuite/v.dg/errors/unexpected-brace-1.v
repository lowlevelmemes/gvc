// An unexpected closing brace is reported once, and the parser goes on,
// rather than reporting it forever to a caller that waits for something
// else.
fn main() {
	println(1, } // { dg-error "unexpected '.' in expression" }
}

// { dg-prune-output "error:" }
