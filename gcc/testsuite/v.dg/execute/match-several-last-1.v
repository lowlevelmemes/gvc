// A match branch of several variants narrows its subject to them, for the
// fields that they share, also as the last branch of an exhaustive match.
module main

struct Foo {
	num int
}

struct Bar {
	text string
}

struct Baz {
	text string
}

type FBB = Bar | Baz | Foo

fn main() {
	for a in [FBB(Bar{'b'}), Baz{'z'}, Foo{1}] {
		match a {
			Foo {
				println(a.num)
			}
			Bar, Baz {
				println(a.text)
			}
		}
	}
}

// { dg-do run }
// { dg-output "b(\r\n|\n|\r)z(\r\n|\n|\r)1" }
