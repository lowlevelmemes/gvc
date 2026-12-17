// As in the official compiler, the untyped array of the builtin module is
// for a few library modules only.
fn describe(a array) int { // { dg-error "'array' is an internal type" }
	return a.len
}

fn main() {
	println(describe([1, 2, 3]))
}
