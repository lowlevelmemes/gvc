// An array of other elements is not inserted into an array, as with the
// official compiler, but for elements that convert to the interface
// that its elements are of.
module main

interface Named {
	name() string
}

struct Country {
	code string
}

fn (c Country) name() string {
	return c.code
}

fn main() {
	mut ints := [1, 2]
	ints.insert(0, [u8(3), 4]) // { dg-error "cannot insert '\\\[\\\]u8' to '\\\[\\\]int'" }
	ints.prepend(...[i8(5)]) // { dg-error "cannot prepend '\\\[\\\]i8' to '\\\[\\\]int'" }
	mut bytes := []u8{}
	bytes.insert(0, [3, 4]) // { dg-error "cannot insert '\\\[\\\]int' to '\\\[\\\]u8'" }
	bytes.insert(0, 5)
	mut values := []Named{}
	values.insert(0, [Country{'IT'}])
	println('${ints} ${values.len} ${bytes}')
}
