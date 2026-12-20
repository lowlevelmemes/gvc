// Structs are embedded before the fields, and attributes say something.
// { dg-do compile }

struct Point {
	x int
}

struct Late {
	a int
	Point // { dg-error "struct embedding must be declared at the beginning of the struct body" }
}

struct Section {
mut:
	Point // { dg-error "struct embedding must be declared at the beginning of the struct body" }
}

@[] // { dg-error "attributes cannot be empty" }
fn bare() {
}

fn main() {
}
