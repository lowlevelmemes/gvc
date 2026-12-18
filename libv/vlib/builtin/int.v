// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module builtin

const hex_digits = '0123456789abcdef'

// u64_to_base returns `n` in base `base` (2 to 36), with at least
// `min_digits` digits.
fn u64_to_base(n u64, base int, min_digits int) string {
	digits := '0123456789abcdefghijklmnopqrstuvwxyz'
	mut buf := []u8{len: 64}
	mut i := 64
	mut u := n
	for u != 0 || 64 - i < min_digits || i == 64 {
		i--
		buf[i] = digits[int(u % u64(base))]
		u /= u64(base)
		if u == 0 && 64 - i >= min_digits {
			break
		}
	}
	return buf[i..].bytestr()
}

// u128_to_base returns `n` in base `base` (2 to 36), with at least
// `min_digits` digits.
fn u128_to_base(n u128, base int, min_digits int) string {
	digits := '0123456789abcdefghijklmnopqrstuvwxyz'
	mut buf := []u8{len: 128}
	mut i := 128
	mut u := n
	for {
		i--
		buf[i] = digits[int(u % u128(base))]
		u /= u128(base)
		if u == u128(0) && 128 - i >= min_digits {
			break
		}
	}
	return buf[i..].bytestr()
}

// hex returns `n` in hexadecimal, with lower case digits, as its unsigned
// bit pattern: always two digits, as in the official builtin module.
pub fn (n i8) hex() string {
	return u64_to_base(u64(n) & u64(0xff), 16, 2)
}

// hex_full returns `n` in hexadecimal, padded with zeros to its width.
pub fn (n i8) hex_full() string {
	return u64_to_base(u64(n) & u64(0xff), 16, 2)
}

// hex returns `n` in hexadecimal, with lower case digits, as its unsigned
// bit pattern.
pub fn (n i16) hex() string {
	return u64_to_base(u64(n) & u64(0xffff), 16, 1)
}

// hex_full returns `n` in hexadecimal, padded with zeros to its width.
pub fn (n i16) hex_full() string {
	return u64_to_base(u64(n) & u64(0xffff), 16, 4)
}

// hex returns `n` in hexadecimal, with lower case digits, as its unsigned
// bit pattern.
fn (n i32) hex() string {
	return u64_to_base(u64(n) & u64(0xffffffff), 16, 1)
}

// hex_full returns `n` in hexadecimal, padded with zeros to its width.
fn (n i32) hex_full() string {
	return u64_to_base(u64(n) & u64(0xffffffff), 16, 8)
}

// hex returns the low 32 bits of `n` in hexadecimal, with lower case
// digits, as the official builtin module does, whatever the width of int.
pub fn (n int) hex() string {
	return u64_to_base(u64(u32(n)), 16, 1)
}

// hex_full returns the low 32 bits of `n` in hexadecimal, padded with zeros
// to eight digits, as the official builtin module does.
pub fn (n int) hex_full() string {
	return u64_to_base(u64(u32(n)), 16, 8)
}

// hex returns `n` in hexadecimal, with lower case digits, as its unsigned
// bit pattern.
pub fn (n i64) hex() string {
	return u64_to_base(u64(n) & u64(0xffffffffffffffff), 16, 1)
}

// hex_full returns `n` in hexadecimal, padded with zeros to its width.
pub fn (n i64) hex_full() string {
	return u64_to_base(u64(n) & u64(0xffffffffffffffff), 16, 16)
}

// hex returns `n` in hexadecimal, with lower case digits, as its unsigned
// bit pattern: always two digits, as in the official builtin module.
pub fn (n u8) hex() string {
	return u64_to_base(u64(n) & u64(0xff), 16, 2)
}

// hex_full returns `n` in hexadecimal, padded with zeros to its width.
pub fn (n u8) hex_full() string {
	return u64_to_base(u64(n) & u64(0xff), 16, 2)
}

// hex returns `n` in hexadecimal, with lower case digits, as its unsigned
// bit pattern.
pub fn (n u16) hex() string {
	return u64_to_base(u64(n) & u64(0xffff), 16, 1)
}

// hex_full returns `n` in hexadecimal, padded with zeros to its width.
pub fn (n u16) hex_full() string {
	return u64_to_base(u64(n) & u64(0xffff), 16, 4)
}

// hex returns `n` in hexadecimal, with lower case digits, as its unsigned
// bit pattern.
pub fn (n u32) hex() string {
	return u64_to_base(u64(n) & u64(0xffffffff), 16, 1)
}

// hex_full returns `n` in hexadecimal, padded with zeros to its width.
pub fn (n u32) hex_full() string {
	return u64_to_base(u64(n) & u64(0xffffffff), 16, 8)
}

// hex returns `n` in hexadecimal, with lower case digits, as its unsigned
// bit pattern.
fn (n uint) hex() string {
	return u64_to_base(u64(n) & (u64(~uint(0))), 16, 1)
}

// hex_full returns `n` in hexadecimal, padded with zeros to its width.
fn (n uint) hex_full() string {
	return u64_to_base(u64(n) & (u64(~uint(0))), 16, int(sizeof(int)) * 2)
}

// hex returns `n` in hexadecimal, with lower case digits, as its unsigned
// bit pattern.
pub fn (n u64) hex() string {
	return u64_to_base(u64(n) & u64(0xffffffffffffffff), 16, 1)
}

// hex_full returns `n` in hexadecimal, padded with zeros to its width.
pub fn (n u64) hex_full() string {
	return u64_to_base(u64(n) & u64(0xffffffffffffffff), 16, 16)
}

// hex returns `n` in hexadecimal, with lower case digits.
pub fn (n u128) hex() string {
	return u128_to_base(n, 16, 1)
}

// hex_full returns `n` in hexadecimal, padded with zeros to 32 digits.
pub fn (n u128) hex_full() string {
	return u128_to_base(n, 16, 32)
}

// bin returns `n` in binary.
pub fn (n u128) bin() string {
	return u128_to_base(n, 2, 1)
}

// str_base returns `n` in base `base` (2 to 36).
pub fn (n u128) str_base(base int) string {
	return u128_to_base(n, base, 1)
}

// char_str returns the character of the code point in the low bits of `n`.
pub fn (n u128) char_str() string {
	return rune(n).str()
}

// char_str returns the character of the code point in the low bits of `n`.
pub fn (n i128) char_str() string {
	return rune(n).str()
}

// hex returns `n` in hexadecimal, as its unsigned bit pattern.
pub fn (n i128) hex() string {
	return u128_to_base(u128(n), 16, 1)
}

// hex_full returns `n` in hexadecimal, padded with zeros to 32 digits.
fn (n i128) hex_full() string {
	return u128_to_base(u128(n), 16, 32)
}

// u128_digits is the number that the decimal digits of `s` write, or 0 for
// anything else, or for a number too large for a u128.
fn u128_digits(s string) u128 {
	if s.len == 0 {
		return 0
	}
	max := ~u128(0)
	mut v := u128(0)
	for c in s {
		if c < `0` || c > `9` {
			return 0
		}
		d := u128(c - `0`)
		if v > (max - d) / 10 {
			return 0
		}
		v = v * 10 + d
	}
	return v
}

// u128 parses `s` as an unsigned 128-bit integer of decimal digits, with an
// optional `+`, as the official builtin module does: anything else, or a
// number too large, gives 0.
pub fn (s string) u128() u128 {
	if s.len > 0 && s[0] == `+` {
		return u128_digits(s[1..])
	}
	return u128_digits(s)
}

// i128 parses `s` as a signed 128-bit integer of decimal digits, with an
// optional sign: anything else gives 0.
pub fn (s string) i128() i128 {
	if s.len > 0 && s[0] == `-` {
		return -i128(u128_digits(s[1..]))
	}
	if s.len > 0 && s[0] == `+` {
		return i128(u128_digits(s[1..]))
	}
	return i128(u128_digits(s))
}
