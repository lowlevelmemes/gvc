// The hexadecimal digits of integers, as the official builtin module writes
// them: two for u8 and i8, the low 32 bits for int, and all 64 bits for
// integer literals.
module main

fn main() {
	println(5.hex2())
	println((-1).hex())
	println((-1).hex_full())
	println(0x1_0000_0000.hex())
	println(int(0x1_0000_000f).hex_full())
	println(char(5).hex())
	println(u8(7).str_escaped())
	println('u8(0): ' + u8(0).hex() + ' ' + u8(0).hex_full())
	println('u8(5): ' + u8(5).hex() + ' ' + u8(5).hex_full())
	println('u8(100): ' + u8(100).hex() + ' ' + u8(100).hex_full())
	println('u8(0): ' + u8(0).hex() + ' ' + u8(0).hex_full())
	println('i8(0): ' + i8(0).hex() + ' ' + i8(0).hex_full())
	println('i8(5): ' + i8(5).hex() + ' ' + i8(5).hex_full())
	println('i8(100): ' + i8(100).hex() + ' ' + i8(100).hex_full())
	println('i8(-1): ' + i8(-1).hex() + ' ' + i8(-1).hex_full())
	println('i8(-100): ' + i8(-100).hex() + ' ' + i8(-100).hex_full())
	println('u16(0): ' + u16(0).hex() + ' ' + u16(0).hex_full())
	println('u16(5): ' + u16(5).hex() + ' ' + u16(5).hex_full())
	println('u16(100): ' + u16(100).hex() + ' ' + u16(100).hex_full())
	println('u16(0): ' + u16(0).hex() + ' ' + u16(0).hex_full())
	println('i16(0): ' + i16(0).hex() + ' ' + i16(0).hex_full())
	println('i16(5): ' + i16(5).hex() + ' ' + i16(5).hex_full())
	println('i16(100): ' + i16(100).hex() + ' ' + i16(100).hex_full())
	println('i16(-1): ' + i16(-1).hex() + ' ' + i16(-1).hex_full())
	println('i16(-100): ' + i16(-100).hex() + ' ' + i16(-100).hex_full())
	println('u32(0): ' + u32(0).hex() + ' ' + u32(0).hex_full())
	println('u32(5): ' + u32(5).hex() + ' ' + u32(5).hex_full())
	println('u32(100): ' + u32(100).hex() + ' ' + u32(100).hex_full())
	println('u32(0): ' + u32(0).hex() + ' ' + u32(0).hex_full())
	println('int(0): ' + int(0).hex() + ' ' + int(0).hex_full())
	println('int(5): ' + int(5).hex() + ' ' + int(5).hex_full())
	println('int(100): ' + int(100).hex() + ' ' + int(100).hex_full())
	println('int(-1): ' + int(-1).hex() + ' ' + int(-1).hex_full())
	println('int(-100): ' + int(-100).hex() + ' ' + int(-100).hex_full())
	println('i64(0): ' + i64(0).hex() + ' ' + i64(0).hex_full())
	println('i64(5): ' + i64(5).hex() + ' ' + i64(5).hex_full())
	println('i64(100): ' + i64(100).hex() + ' ' + i64(100).hex_full())
	println('i64(-1): ' + i64(-1).hex() + ' ' + i64(-1).hex_full())
	println('i64(-100): ' + i64(-100).hex() + ' ' + i64(-100).hex_full())
	println('u64(0): ' + u64(0).hex() + ' ' + u64(0).hex_full())
	println('u64(5): ' + u64(5).hex() + ' ' + u64(5).hex_full())
	println('u64(100): ' + u64(100).hex() + ' ' + u64(100).hex_full())
	println('u64(0): ' + u64(0).hex() + ' ' + u64(0).hex_full())
	println(int(5).hex2() + ' ' + 0.hex() + ' ' + 300.hex() + ' ' + 0.hex_full() + ' ' + 5.hex_full())
}

// { dg-do run }
// { dg-output-file "int-hex-1.out" }
