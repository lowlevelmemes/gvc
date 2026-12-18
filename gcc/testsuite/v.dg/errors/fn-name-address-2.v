// As with the official compiler, & of a function is a reference to it,
// which a variable that holds it does not call as it is.
fn five() int {
	return 5
}

fn main() {
	f := &five
	println(f()) // { dg-error "function pointer must be undereferenced first" }
}
