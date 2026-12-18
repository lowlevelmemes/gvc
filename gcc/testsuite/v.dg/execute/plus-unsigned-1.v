// As with the official compiler, the + flag shows the sign of unsigned
// decimal integers too.
fn main() {
	println('${u8(42):+05}|${u16(7):+}|${u32(0):+3}|${u64(18446744073709551615):+05}')
	println('${u128(5):+04}|${i8(42):+05}')
}

// { dg-do run }
// { dg-output "\\+0042\\|\\+7\\| \\+0\\|\\+18446744073709551615(\r\n|\n|\r)\\+005\\|\\+0042" }
