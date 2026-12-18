// As with the official compiler, a struct made on the heap only to read a
// member of it is refused.
struct Foo {
	n int
}

fn main() {
	x := &Foo{6}.n // { dg-error "should not create object instance on the heap to simply access a member" }
	println(x)
}
