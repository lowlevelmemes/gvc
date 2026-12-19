// `?` after a call, or of a field, still propagates only out of a function
// that returns an option, as V's documentation and the official compiler
// have it.

struct S {
	c ?int
}

fn opt() ?int {
	return 5
}

fn f(s S) int {
	y := opt()? // { dg-error "to propagate the Option call" }
	return y + s.c? // { dg-error "to propagate the Option call" }
}

fn main() {
	println(f(S{}))
}
