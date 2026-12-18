// A literal does not pass to a reference parameter, as with the official
// compiler.
module main

fn bump(n &int) int {
	return *n + 1
}

fn main() {
	println(bump(41)) // { dg-error "cannot use 'int literal' as '&int' in argument" }
}
