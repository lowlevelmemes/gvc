// As with the official compiler, a function may pass its variadic
// parameter on to another variadic parameter of the same type as it is.
module main

type Type = int | string

fn inner(t ...Type) int {
	return t.len
}

fn outer(t ...Type) int {
	return inner(t)
}

fn main() {
	println(outer(1, 'a', 2))
	println(outer())
}

// { dg-do run }
// { dg-output "3(\r\n|\n|\r)0" }
