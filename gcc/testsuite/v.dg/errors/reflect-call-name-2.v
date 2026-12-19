// A string known at compile time that names no method names no method.
struct Test {}

fn (t Test) a() int {
	return 1
}

fn main() {
	t := Test{}
	name := 'missing'
	println(t.$name()) // { dg-error "has no method" }
}
