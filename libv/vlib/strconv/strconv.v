// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
//
// Module strconv converts between strings and numbers.
module strconv

fn C.__v_parse_f64(s &u8, len int, ok &bool) f64
fn C.__v_fmt_float(v f64, typ int, prec int, width int, flags int, is_f32 int) string
fn C.__v_fmt_int(v i64, is_signed int, base int, upper int, width int, flags int) string

// byte_to_lower returns the lower case of the ASCII letter `c`.
@[inline]
pub fn byte_to_lower(c u8) u8 {
	return c | 32
}

fn digit_value(c u8) int {
	if c >= `0` && c <= `9` {
		return int(c - `0`)
	}
	lc := c | 32
	if lc >= `a` && lc <= `z` {
		return int(lc - `a`) + 10
	}
	return 99
}

// common_parse_uint2 parses `s` as an unsigned integer in base `_base` (0
// selects the base after a 0x, 0o or 0b prefix, and allows `_`) fitting in
// `_bit_size` bits (0 means int). It returns the value and 0, or an error
// code: -1 wrong base, -2 wrong bit size, -3 overflow, or the 1-based index
// of an invalid character.
pub fn common_parse_uint2(s string, _base int, _bit_size int) (u64, int) {
	mut bit_size := _bit_size
	mut base := _base
	if s.len < 1 {
		return u64(0), 1
	}
	base0 := base == 0
	mut start_index := 0
	if base == 0 {
		base = 10
		if s[0] == `0` && s.len >= 3 {
			match s[1] | 32 {
				`b` {
					base = 2
					start_index += 2
				}
				`o` {
					base = 8
					start_index += 2
				}
				`x` {
					base = 16
					start_index += 2
				}
				else {}
			}
		}
	} else if base < 2 || base > 36 {
		return u64(0), -1
	}
	if bit_size == 0 {
		bit_size = int(sizeof(int)) * 8
	} else if bit_size < 0 || bit_size > 64 {
		return u64(0), -2
	}
	max_val := if bit_size == 64 { max_u64 } else { (u64(1) << u64(bit_size)) - 1 }
	mut underscores := false
	mut n := u64(0)
	if start_index >= s.len {
		return u64(0), start_index + 1
	}
	for i in start_index .. s.len {
		c := s[i]
		if c == `_` && base0 {
			underscores = true
			continue
		}
		d := digit_value(c)
		if d >= base {
			return n, i + 1
		}
		if n > (max_u64 - u64(d)) / u64(base) {
			return max_val, -3
		}
		n = n * u64(base) + u64(d)
		if n > max_val {
			return max_val, -3
		}
	}
	if underscores && (s[start_index] == `_` || s[s.len - 1] == `_`) {
		return u64(0), 1
	}
	return n, 0
}

// common_parse_uint is common_parse_uint2, with errors.
pub fn common_parse_uint(s string, _base int, _bit_size int, error_on_non_digit bool, error_on_high_digit bool) !u64 {
	result, err := common_parse_uint2(s, _base, _bit_size)
	if err != 0 && (error_on_non_digit || error_on_high_digit) {
		match err {
			-1 { return error('common_parse_uint: wrong base ${_base} for ${s}') }
			-2 { return error('common_parse_uint: wrong bit size ${_bit_size} for ${s}') }
			-3 { return error('common_parse_uint: integer overflow ${s}') }
			else { return error('common_parse_uint: syntax error ${s}') }
		}
	}
	return result
}

// parse_uint parses `s` as an unsigned integer, see common_parse_uint2.
pub fn parse_uint(s string, _base int, _bit_size int) !u64 {
	return common_parse_uint(s, _base, _bit_size, true, true)
}

// common_parse_int parses `_s` as a signed integer, with an optional sign.
pub fn common_parse_int(_s string, base int, _bit_size int, error_on_non_digit bool, error_on_high_digit bool) !i64 {
	if _s.len < 1 {
		return error('common_parse_int: syntax error ${_s}')
	}
	mut s := _s
	mut neg := false
	if s[0] == `+` {
		s = s[1..]
	} else if s[0] == `-` {
		neg = true
		s = s[1..]
	}
	mut bit_size := _bit_size
	if bit_size == 0 {
		bit_size = int(sizeof(int)) * 8
	}
	un := common_parse_uint(s, base, 64, error_on_non_digit, error_on_high_digit)!
	cutoff := u64(1) << u64(bit_size - 1)
	if !neg && un >= cutoff {
		return error('common_parse_int: integer overflow ${_s}')
	}
	if neg && un > cutoff {
		return error('common_parse_int: integer overflow ${_s}')
	}
	return if neg { -i64(un) } else { i64(un) }
}

// parse_int parses `_s` as a signed integer in base `base` (0 selects the
// base after a prefix), fitting in `_bit_size` bits.
pub fn parse_int(_s string, base int, _bit_size int) !i64 {
	return common_parse_int(_s, base, _bit_size, true, true)
}

// atoi64 parses `s` as a decimal i64, with an optional sign and `_`
// separators.
pub fn atoi64(s string) !i64 {
	if s == '' {
		return error('strconv.atoi64: parsing "": empty string')
	}
	mut start := 0
	mut neg := false
	if s[0] == `-` || s[0] == `+` {
		start = 1
		neg = s[0] == `-`
		if s.len == 1 {
			return error('strconv.atoi64: parsing "${s}": no number after sign')
		}
	}
	if s[start] == `_` || s[s.len - 1] == `_` {
		return error('strconv.atoi64: parsing "${s}": values cannot start or end with underscores')
	}
	mut x := u64(0)
	mut prev_underscore := false
	for i in start .. s.len {
		c := s[i]
		if c == `_` {
			if prev_underscore {
				return error('strconv.atoi64: parsing "${s}": consecutives underscores are not allowed')
			}
			prev_underscore = true
			continue
		}
		prev_underscore = false
		if c < `0` || c > `9` {
			return error('strconv.atoi64: parsing "${s}": invalid radix 10 character')
		}
		if x > (u64(1) << 63) / 10 {
			return error('strconv.atoi64: parsing "${s}": integer overflow')
		}
		x = x * 10 + u64(c - `0`)
		if (!neg && x > u64(max_i64)) || (neg && x > u64(1) << 63) {
			return error('strconv.atoi64: parsing "${s}": integer overflow')
		}
	}
	return if neg { i64(-x) } else { i64(x) }
}

// atoi parses `s` as a decimal int, with an optional sign and `_`
// separators.
pub fn atoi(s string) !int {
	if s == '' {
		return error('strconv.atoi: parsing "": empty string')
	}
	v := atoi64(s) or { return error(err.msg().replace('atoi64', 'atoi')) }
	if sizeof(int) == 4 && (v > i64(2147483647) || v < i64(-2147483648)) {
		return error('strconv.atoi: parsing "${s}": integer overflow')
	}
	return int(v)
}

// atoi8 parses `s` as a decimal i8.
pub fn atoi8(s string) !i8 {
	v := atoi64(s)!
	if v > 127 || v < -128 {
		return error('strconv.atoi8: parsing "${s}": integer overflow')
	}
	return i8(v)
}

// atoi16 parses `s` as a decimal i16.
pub fn atoi16(s string) !i16 {
	v := atoi64(s)!
	if v > 32767 || v < -32768 {
		return error('strconv.atoi16: parsing "${s}": integer overflow')
	}
	return i16(v)
}

// atoi32 parses `s` as a decimal i32.
pub fn atoi32(s string) !i32 {
	v := atoi64(s)!
	if v > 2147483647 || v < -2147483648 {
		return error('strconv.atoi32: parsing "${s}": integer overflow')
	}
	return i32(v)
}

// atou parses `s` as a decimal unsigned integer.
pub fn atou(s string) !u64 {
	return parse_uint(s, 10, 64)
}

// atof64 parses `s` as a float.
pub fn atof64(s string) !f64 {
	mut ok := false
	v := C.__v_parse_f64(s.str, s.len, &ok)
	if !ok {
		return error('strconv.atof64: parsing "${s}": invalid syntax')
	}
	return v
}

// atof32 parses `s` as an f32.
pub fn atof32(s string) !f32 {
	return f32(atof64(s)!)
}

// atof_quick parses `s` as a float, returning 0 on errors.
pub fn atof_quick(s string) f64 {
	return atof64(s) or { 0.0 }
}

// format_int returns `n` in base `radix` (2 to 36).
pub fn format_int(n i64, radix int) string {
	if radix < 2 || radix > 36 {
		panic('invalid radix: ${radix}')
	}
	if n == 0 {
		return '0'
	}
	if radix <= 16 {
		return C.__v_fmt_int(n, 1, radix, 0, 0, 0)
	}
	neg := n < 0
	mut u := if neg { u64(0) - u64(n) } else { u64(n) }
	return (if neg { '-' } else { '' }) + format_uint(u, radix)
}

// format_uint returns `n` in base `radix` (2 to 36).
pub fn format_uint(n u64, radix int) string {
	if radix < 2 || radix > 36 {
		panic('invalid radix: ${radix}')
	}
	if n == 0 {
		return '0'
	}
	digits := '0123456789abcdefghijklmnopqrstuvwxyz'
	mut buf := []u8{len: 64}
	mut i := 64
	mut u := n
	for u != 0 {
		i--
		buf[i] = digits[int(u % u64(radix))]
		u /= u64(radix)
	}
	return buf[i..].bytestr()
}

// f64_to_str returns `f` in scientific notation with `n_digit` digits
// after the point.
pub fn f64_to_str(f f64, n_digit int) string {
	return C.__v_fmt_float(f, `e`, n_digit, 0, 0, 0)
}

// f32_to_str returns `f` in scientific notation with `n_digit` digits
// after the point.
pub fn f32_to_str(f f32, n_digit int) string {
	return C.__v_fmt_float(f64(f), `e`, n_digit, 0, 0, 1)
}

// ftoa_64 returns the shortest scientific representation of `f`.
pub fn ftoa_64(f f64) string {
	return C.__v_fmt_float(f, `e`, -1, 0, 0, 0)
}

// ftoa_32 returns the shortest scientific representation of `f`.
pub fn ftoa_32(f f32) string {
	return C.__v_fmt_float(f64(f), `e`, -1, 0, 0, 1)
}

// f64_to_str_l returns `f` in decimal notation.
pub fn f64_to_str_l(f f64) string {
	return C.__v_fmt_float(f, `f`, -1, 0, 0, 0)
}

// f32_to_str_l returns `f` in decimal notation.
pub fn f32_to_str_l(f f32) string {
	return C.__v_fmt_float(f64(f), `f`, -1, 0, 0, 1)
}

// f64_to_str_lnd returns `f` in decimal notation with `dec_digit` digits
// after the point.
pub fn f64_to_str_lnd(f f64, dec_digit int) string {
	return C.__v_fmt_float(f, `f`, dec_digit, 0, 0, 0)
}
