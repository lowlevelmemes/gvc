// As with the official compiler, the attributes of a static method are
// iterated through a variable given it.
struct Foo {}

@['bar']
fn Foo.bar() {}

fn main() {
	$for f in Foo.bar.attributes { // { dg-error "but 'Foo.bar' is not a type or variable name" }
		println(f.name)
	}
}
