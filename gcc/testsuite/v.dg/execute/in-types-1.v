// As with the official compiler, `x in [A, B]` of a sum X and types tests
// whether X holds one of them.
module main

struct Foo1 {}

struct Foo2 {}

struct Foo3 {}

type Foo = Foo1 | Foo2 | Foo3

fn main() {
	foo := Foo(Foo3{})
	println(foo in [Foo1, Foo3])
	println(foo !in [Foo1, Foo2])
	println(foo in [Foo3])
}

// { dg-do run }
// { dg-output "true(\r\n|\n|\r)true(\r\n|\n|\r)true" }
