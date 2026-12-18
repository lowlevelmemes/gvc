// As with the official compiler, a value aligned left with zero padding
// and no + flag is followed by zeros: a decimal integer, a string, or a
// float without a precision; a hexadecimal number or a float with a
// precision by spaces.
module main

fn main() {
	println('[${8:-010}]')
	println('[${-8:-010}]')
	println('[${1.5:-010}]')
	println('[${1.5:-010.2f}]')
	println('[${'ab':-05}]')
	println('[${8:-+05}]')
	println('[${255:-08x}]')
}

// { dg-do run }
// { dg-output "\\\[8000000000\\\](\r\n|\n|\r)\\\[-800000000\\\](\r\n|\n|\r)\\\[1.50000000\\\](\r\n|\n|\r)\\\[1.50      \\\](\r\n|\n|\r)\\\[ab000\\\](\r\n|\n|\r)\\\[\\+8   \\\](\r\n|\n|\r)\\\[ff      \\\]" }
