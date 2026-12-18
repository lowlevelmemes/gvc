// As with the official compiler, Enum.from_string gives an option, and
// Enum.from fails with `invalid value`.
module main

enum Color {
	red
	green
}

fn main() {
	println(Color.from_string('green'))
	println(Color.from_string('blue'))
	c := Color.from_string('red') or { Color.green }
	println(c)
	Color.from('x') or { println('[${err.msg()}] ${err.code()}') }
	Color.from(7) or { println('[${err.msg()}]') }
}

// { dg-do run }
// { dg-output "Option\\(green\\)(\r\n|\n|\r)Option\\(none\\)(\r\n|\n|\r)red(\r\n|\n|\r)\\\[invalid value\\\] 0(\r\n|\n|\r)\\\[invalid value\\\]" }
