// As V's documentation has it, insert(i, ...a) and prepend(...a) convert
// the elements of an array to the interface that the elements of the
// array they go into are of.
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
	codes := [Country{'IT'}, Country{'US'}]
	mut values := []Named{}
	values << Country{'FR'}
	values.insert(1, ...codes)
	values.prepend(...[Country{'DE'}])
	println(values.map(it.name()))
	println(values[1] is Country)
}

// { dg-do run }
// { dg-output "\\\['DE', 'FR', 'IT', 'US'\\\](\r\n|\n|\r)true" }
