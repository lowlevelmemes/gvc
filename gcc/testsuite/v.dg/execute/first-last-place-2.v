// first () of an empty array panics, also when it is assigned through.
module main

struct Item {
mut:
	n int
}

fn main() {
	mut items := []Item{}
	println('start')
	items.first().n = 1
}

// { dg-do run }
// { dg-shouldfail "empty" }
// { dg-output "start(\r\n|\n|\r)V panic: array.first: array is empty" }
