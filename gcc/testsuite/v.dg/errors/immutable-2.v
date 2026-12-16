struct Foo {
	x int
}

fn (f Foo) bar() {
	f.x = 3 // { dg-error "cannot modify 'f.x'" }
}

fn main() {}
