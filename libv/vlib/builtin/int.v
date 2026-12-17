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

// bin returns `n` in binary, as its unsigned bit pattern.
pub fn (n i8) bin() string {
	return u64_to_base(u64(n) & u64(0xff), 2, 1)
}

// str_base returns `n` in base `base` (2 to 36).
pub fn (n i8) str_base(base int) string {
	if n < 0 {
		return '-' + u64_to_base(u64(-i64(n)), base, 1)
	}
	return u64_to_base(u64(n), base, 1)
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

// bin returns `n` in binary, as its unsigned bit pattern.
pub fn (n i16) bin() string {
	return u64_to_base(u64(n) & u64(0xffff), 2, 1)
}

// str_base returns `n` in base `base` (2 to 36).
pub fn (n i16) str_base(base int) string {
	if n < 0 {
		return '-' + u64_to_base(u64(-i64(n)), base, 1)
	}
	return u64_to_base(u64(n), base, 1)
}

// hex returns `n` in hexadecimal, with lower case digits, as its unsigned
// bit pattern.
pub fn (n i32) hex() string {
	return u64_to_base(u64(n) & u64(0xffffffff), 16, 1)
}

// hex_full returns `n` in hexadecimal, padded with zeros to its width.
pub fn (n i32) hex_full() string {
	return u64_to_base(u64(n) & u64(0xffffffff), 16, 8)
}

// bin returns `n` in binary, as its unsigned bit pattern.
pub fn (n i32) bin() string {
	return u64_to_base(u64(n) & u64(0xffffffff), 2, 1)
}

// str_base returns `n` in base `base` (2 to 36).
pub fn (n i32) str_base(base int) string {
	if n < 0 {
		return '-' + u64_to_base(u64(-i64(n)), base, 1)
	}
	return u64_to_base(u64(n), base, 1)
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

// bin returns `n` in binary, as its unsigned bit pattern.
pub fn (n int) bin() string {
	return u64_to_base(u64(n) & (u64(~uint(0))), 2, 1)
}

// str_base returns `n` in base `base` (2 to 36).
pub fn (n int) str_base(base int) string {
	if n < 0 {
		return '-' + u64_to_base(u64(-i64(n)), base, 1)
	}
	return u64_to_base(u64(n), base, 1)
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

// bin returns `n` in binary, as its unsigned bit pattern.
pub fn (n i64) bin() string {
	return u64_to_base(u64(n) & u64(0xffffffffffffffff), 2, 1)
}

// str_base returns `n` in base `base` (2 to 36).
pub fn (n i64) str_base(base int) string {
	if n < 0 {
		return '-' + u64_to_base(u64(-i64(n)), base, 1)
	}
	return u64_to_base(u64(n), base, 1)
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

// bin returns `n` in binary, as its unsigned bit pattern.
pub fn (n u8) bin() string {
	return u64_to_base(u64(n) & u64(0xff), 2, 1)
}

// str_base returns `n` in base `base` (2 to 36).
pub fn (n u8) str_base(base int) string {
	return u64_to_base(u64(n), base, 1)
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

// bin returns `n` in binary, as its unsigned bit pattern.
pub fn (n u16) bin() string {
	return u64_to_base(u64(n) & u64(0xffff), 2, 1)
}

// str_base returns `n` in base `base` (2 to 36).
pub fn (n u16) str_base(base int) string {
	return u64_to_base(u64(n), base, 1)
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

// bin returns `n` in binary, as its unsigned bit pattern.
pub fn (n u32) bin() string {
	return u64_to_base(u64(n) & u64(0xffffffff), 2, 1)
}

// str_base returns `n` in base `base` (2 to 36).
pub fn (n u32) str_base(base int) string {
	return u64_to_base(u64(n), base, 1)
}

// hex returns `n` in hexadecimal, with lower case digits, as its unsigned
// bit pattern.
pub fn (n uint) hex() string {
	return u64_to_base(u64(n) & (u64(~uint(0))), 16, 1)
}

// hex_full returns `n` in hexadecimal, padded with zeros to its width.
pub fn (n uint) hex_full() string {
	return u64_to_base(u64(n) & (u64(~uint(0))), 16, int(sizeof(int)) * 2)
}

// bin returns `n` in binary, as its unsigned bit pattern.
pub fn (n uint) bin() string {
	return u64_to_base(u64(n) & (u64(~uint(0))), 2, 1)
}

// str_base returns `n` in base `base` (2 to 36).
pub fn (n uint) str_base(base int) string {
	return u64_to_base(u64(n), base, 1)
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

// bin returns `n` in binary, as its unsigned bit pattern.
pub fn (n u64) bin() string {
	return u64_to_base(u64(n) & u64(0xffffffffffffffff), 2, 1)
}

// str_base returns `n` in base `base` (2 to 36).
pub fn (n u64) str_base(base int) string {
	return u64_to_base(u64(n), base, 1)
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

// hex returns `n` in hexadecimal, as its unsigned bit pattern.
pub fn (n i128) hex() string {
	return u128_to_base(u128(n), 16, 1)
}

// hex_full returns `n` in hexadecimal, padded with zeros to 32 digits.
pub fn (n i128) hex_full() string {
	return u128_to_base(u128(n), 16, 32)
}

// bin returns `n` in binary, as its unsigned bit pattern.
pub fn (n i128) bin() string {
	return u128_to_base(u128(n), 2, 1)
}

// str_base returns `n` in base `base` (2 to 36).
pub fn (n i128) str_base(base int) string {
	if n < i128(0) {
		return '-' + u128_to_base(u128(-n), base, 1)
	}
	return u128_to_base(u128(n), base, 1)
}

// u128 parses `s` as an unsigned 128-bit integer, with an optional 0x, 0o
// or 0b prefix and `_` separators; it stops at the first invalid
// character.
pub fn (s string) u128() u128 {
	mut i := 0
	mut base := u128(10)
	if s.len > 2 && s[0] == `0` {
		c := s[1] | 32
		if c == `x` {
			base = 16
			i = 2
		} else if c == `o` {
			base = 8
			i = 2
		} else if c == `b` {
			base = 2
			i = 2
		}
	}
	mut v := u128(0)
	for i < s.len {
		c := s[i]
		i++
		if c == `_` {
			continue
		}
		mut d := u128(99)
		if c >= `0` && c <= `9` {
			d = u128(c - `0`)
		} else if (c | 32) >= `a` && (c | 32) <= `z` {
			d = u128((c | 32) - `a`) + 10
		}
		if d >= base {
			break
		}
		v = v * base + d
	}
	return v
}

// i128 parses `s` as a signed 128-bit integer.
pub fn (s string) i128() i128 {
	if s.len > 0 && s[0] == `-` {
		return -i128(s[1..].u128())
	}
	if s.len > 0 && s[0] == `+` {
		return i128(s[1..].u128())
	}
	return i128(s.u128())
}
