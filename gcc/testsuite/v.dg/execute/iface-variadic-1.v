// The variadic parameters of interface methods take their arguments in an
// array, or an array decomposed for them.
module main

interface Joiner {
	join(sep string, parts ...int) string
}

struct J {}

fn (j J) join(sep string, parts ...int) string {
	return parts.map(it.str()).join(sep)
}

fn main() {
	j := Joiner(J{})
	println(j.join(',', 1, 2, 3))
	println(j.join('-'))
	a := [4, 5]
	println(j.join('+', ...a))
}

// { dg-do run }
// { dg-output "1,2,3(\r\n|\n|\r)(\r\n|\n|\r)4\\+5" }
