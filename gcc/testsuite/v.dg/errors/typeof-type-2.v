// As with the official compiler, `typeof(expr)` as a type does not let
// the expression propagate where the function does not return a result.
fn get() !int {
	return 3
}

fn show() int {
	f := fn () !typeof(get()! * 2) { // { dg-error "to propagate the Result call" }
		return get()! * 2
	}
	return f() or { 0 }
}

fn main() {
	println(show())
}
