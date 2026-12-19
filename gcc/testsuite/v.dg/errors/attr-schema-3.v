// An attribute schema is no value.
@[attribute]
struct Route {
	path string
}

fn main() {
	r := Route{} // { dg-error "cannot initialize struct" }
	_ = r
}
