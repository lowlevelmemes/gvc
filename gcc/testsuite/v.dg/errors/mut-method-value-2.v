// As with the official compiler, a method with a mut receiver of a local
// variable taken as a value is not returned.
struct Counter {
mut:
	n int
}

fn (mut c Counter) bump(by int) {
	c.n += by
}

fn make() fn (int) {
	mut c := Counter{}
	return c.bump // { dg-error "a method value with a mutable local receiver cannot escape its call site" }
}

fn main() {
	f := make()
	f(1)
}

fn keeper(mut c Counter) fn (int) {
	return c.bump // { dg-error "a method value with a mutable local receiver cannot escape its call site" }
}
