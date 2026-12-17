// A `.name:` line after a map value is the next key, an enum value, not a
// method of that value.
module main

enum Foo {
	a
	b
	c
}

fn main() {
	m := {
		Foo.a: 'A'
		.b:    'B'
		.c:    'C'.to_lower()
	}
	println(m)
	n := {
		'x': Foo.a
		'y': .b
	}
	println(n)
	s := 'chain'
		.to_upper()
	println(s)
}

// { dg-do run }
// { dg-output-file "map-enum-key-1.out" }
