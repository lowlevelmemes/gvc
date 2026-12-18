// { dg-do run }
// { dg-output-file "comptime-fn-attrs-1.out" }

@['bar'; 'foo']
fn abc() {
}

@[deprecated: 'old']
fn old() {
}

struct Foo {}

@['bar']
fn Foo.bar() {
}

fn main() {
	// The attributes of a function, a static method, and of an immutable
	// variable given one.
	$for f in abc.attributes {
		println('${f.name} ${f.has_arg}')
	}
	$for f in old.attributes {
		println('${f.name} ${f.has_arg} ${f.arg}')
	}
	a := Foo.bar
	$for f in a.attributes {
		println(f.name)
	}
	b := abc
	$for f in b.attributes {
		println(f.name)
	}
}
