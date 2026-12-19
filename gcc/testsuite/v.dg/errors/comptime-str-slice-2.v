// A slice of a string without its start is not known at compile time, as
// with the official compiler.
const route = '/users/:id/posts'

fn main() {
	head := route[..6]
	$if head == '/users' { // { dg-error "definition of 'head' is unknown at compile time" }
		println(head)
	}
}
