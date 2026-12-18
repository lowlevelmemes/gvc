// As with the official compiler, an i128 formatted in another base than
// ten is its bit pattern, and narrower integers keep their sign.
fn main() {
	println('${i128(-1):x} ${i128(-2):X} ${i128(-8):o}')
	println('${i128(-5):d} ${i128(-5)} ${i64(-1):x} ${i8(-5):b}')
}

// { dg-do run }
// { dg-output "ffffffffffffffffffffffffffffffff FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFE 3777777777777777777777777777777777777777770(\r\n|\n|\r)-5 -5 -1 -101" }
