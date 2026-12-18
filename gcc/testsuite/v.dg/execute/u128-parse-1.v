// As with the official builtin module, string.u128() and i128() take
// decimal digits with an optional sign; anything else, or a number too
// large for a u128, gives 0.
module main

fn main() {
	println('12345'.u128())
	println('+12345'.u128())
	println('-12345'.i128())
	println('12x45'.i128())
	println('0x1f'.u128())
	println('1_000'.u128())
	println(''.u128())
	println('340282366920938463463374607431768211456'.u128())
	println('340282366920938463463374607431768211455'.u128())
	println('-+5'.i128())
}

// { dg-do run }
// { dg-output "12345(\r\n|\n|\r)12345(\r\n|\n|\r)-12345(\r\n|\n|\r)0(\r\n|\n|\r)0(\r\n|\n|\r)0(\r\n|\n|\r)0(\r\n|\n|\r)0(\r\n|\n|\r)340282366920938463463374607431768211455(\r\n|\n|\r)0" }
