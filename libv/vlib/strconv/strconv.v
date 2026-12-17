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

// common_parse_uint2 parses `s` as an unsigned integer in base `_base`
// (0 takes the base after a 0x, 0o or 0b prefix, or 8 after a leading 0,
// or 10) fitting in `_bit_size` bits (0 means int), with `_` between
// digits.  It returns the value and 0, or an error code: -2 a wrong bit
// size, -3 an overflow (with the largest value), or the 1-based index of
// an invalid character, or 1, as the official strconv module does.
pub fn common_parse_uint2(s string, _base int, _bit_size int) (u64, int) {
	if s.len == 0 {
		return u64(0), 1
	}
	mut base := _base
	mut i := 0
	if base == 0 {
		base = 10
		if s[0] == `0` {
			base = 8
			if s.len >= 3 {
				match s[1] | 32 {
					`b` {
						base = 2
						i = 2
					}
					`o` {
						i = 2
					}
					`x` {
						base = 16
						i = 2
					}
					else {}
				}
				if i == 2 && s[2] == `_` {
					i++
				}
			}
		}
	}
	mut bit_size := _bit_size
	if bit_size == 0 {
		bit_size = int(sizeof(int)) * 8
	} else if bit_size < 0 || bit_size > 64 {
		return u64(0), -2
	}
	if i == s.len || base < 1 {
		return u64(0), 1
	}
	max_val := if bit_size == 64 { max_u64 } else { (u64(1) << u64(bit_size)) - 1 }
	cutoff := max_u64 / u64(base) + 1
	mut n := u64(0)
	start := i
	for ; i < s.len; i++ {
		c := s[i]
		if c == `_` {
			if i == start || i == s.len - 1 || s[i - 1] == `_` || s[i + 1] == `_` {
				return u64(0), 1
			}
			continue
		}
		d := digit_value(c)
		if d >= base {
			return n, i + 1
		}
		if n >= cutoff {
			return max_val, -3
		}
		n *= u64(base)
		if n > max_val || u64(d) > max_val - n {
			return max_val, -3
		}
		n += u64(d)
	}
	return n, 0
}

// common_parse_uint is common_parse_uint2, with errors when either of
// `error_on_non_digit` and `error_on_high_digit` is true.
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

// parse_uint parses `s` as an unsigned integer, see common_parse_uint2;
// `_` is accepted only with base 0.
pub fn parse_uint(s string, _base int, _bit_size int) !u64 {
	n := common_parse_uint(s, _base, _bit_size, true, true)!
	if _base != 0 && s.contains_u8(`_`) {
		return error('common_parse_uint: syntax error ${s}')
	}
	return n
}

// common_parse_int parses `_s` as a signed integer, with an optional sign,
// see common_parse_uint2.  A value that fits in the unsigned range of
// `_bit_size` bits but not in the signed one is an error with
// `error_on_high_digit`, and else cut to the nearest.
pub fn common_parse_int(_s string, base int, _bit_size int, error_on_non_digit bool, error_on_high_digit bool) !i64 {
	if _s.len == 0 {
		if error_on_non_digit || error_on_high_digit {
			return error('common_parse_int: syntax error ${_s}')
		}
		return i64(0)
	}
	bit_size := if _bit_size == 0 { int(sizeof(int)) * 8 } else { _bit_size }
	neg := _s[0] == `-`
	s := if _s[0] == `-` || _s[0] == `+` { _s[1..] } else { _s }
	un := common_parse_uint(s, base, bit_size, error_on_non_digit, error_on_high_digit)!
	if un == 0 {
		return i64(0)
	}
	cutoff := u64(1) << u64(bit_size - 1)
	if !neg && un >= cutoff {
		if error_on_high_digit {
			return error('common_parse_int: integer overflow ${_s}')
		}
		return i64(cutoff - 1)
	}
	if neg && un > cutoff {
		if error_on_high_digit {
			return error('common_parse_int: integer overflow ${_s}')
		}
		return -i64(cutoff)
	}
	return if neg { -i64(un) } else { i64(un) }
}

// parse_int parses `_s` as a signed integer in base `base` (0 selects the
// base after a prefix), fitting in `_bit_size` bits, see common_parse_int;
// `_` is accepted only with base 0.
pub fn parse_int(_s string, base int, _bit_size int) !i64 {
	n := common_parse_int(_s, base, _bit_size, true, false)!
	if base != 0 && _s.contains_u8(`_`) {
		return error('common_parse_uint: syntax error ${_s}')
	}
	return n
}

// atoi_check returns the sign of the decimal `s` and where its digits
// start, or the errors of the official strconv.atoi.
fn atoi_check(s string) !(i64, int) {
	if s == '' {
		return error('strconv.atoi: parsing "": empty string')
	}
	start := if s[0] == `-` || s[0] == `+` { 1 } else { 0 }
	sign := if s[0] == `-` { i64(-1) } else { i64(1) }
	if s.len - start < 1 {
		return error('strconv.atoi: parsing "${s}": no number after sign')
	}
	if s[start] == `_` || s[s.len - 1] == `_` {
		return error('strconv.atoi: parsing "${s}": values cannot start or end with underscores')
	}
	return sign, start
}

// atoi_range parses the decimal `s`, with an optional sign and `_`
// between digits, as a number from `min` to `max`; `name` is the
// function in the errors.
fn atoi_range(s string, min i64, max i64, name string) !i64 {
	sign, start := atoi_check(s)!
	mut x := i64(0)
	mut underscore := false
	for c in s[start..] {
		if c == `_` {
			if underscore {
				return error('strconv.${name}: parsing "${s}": consecutives underscores are not allowed')
			}
			underscore = true
			continue
		}
		underscore = false
		if c < `0` || c > `9` {
			return error('strconv.${name}: parsing "${s}": invalid radix 10 character')
		}
		d := i64(c - `0`) * sign
		if name == 'atoi64' {
			// No wider type to hold the value: check each step.
			if (x > 0 && x > max / 10) || (x > 0 && d > max - x * 10) {
				return error('strconv.atoi64: parsing "${s}": integer overflow')
			}
			if (x < 0 && x < min / 10) || (x < 0 && d < min - x * 10) {
				return error('strconv.atoi64: parsing "${s}": integer underflow')
			}
			x = x * 10 + d
			continue
		}
		x = x * 10 + d
		if sign == 1 && x > max {
			return error('strconv.${name}: parsing "${s}": integer overflow')
		}
		if x < min {
			return error('strconv.${name}: parsing "${s}": integer underflow')
		}
	}
	return x
}

// atoi64 parses the decimal `s`, with an optional sign and `_` between
// digits, as an i64.
pub fn atoi64(s string) !i64 {
	return atoi_range(s, min_i64, max_i64, 'atoi64')!
}

// atoi parses the decimal `s`, with an optional sign and `_` between
// digits, as an int of the range of i32, as the official strconv module
// does.
pub fn atoi(s string) !int {
	return int(atoi_range(s, min_i32, max_i32, 'atoi')!)
}

// atoi8 parses the decimal `s` as an i8.
pub fn atoi8(s string) !i8 {
	return i8(atoi_range(s, min_i8, max_i8, 'atoi')!)
}

// atoi16 parses the decimal `s` as an i16.
pub fn atoi16(s string) !i16 {
	return i16(atoi_range(s, min_i16, max_i16, 'atoi')!)
}

// atoi32 parses the decimal `s` as an i32.
pub fn atoi32(s string) !i32 {
	return i32(atoi_range(s, min_i32, max_i32, 'atoi')!)
}

// atou parses the decimal `s` as an u32.
pub fn atou(s string) !u32 {
	return u32(atou_common(s, max_u32)!)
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

// sci_str returns `f` in scientific notation with at most `n_digit`
// digits after the point (at least 1), as the official strconv module
// does: the digits of the shortest decimal number that converts back to
// `f`, rounded half up, or for a subnormal `f`, its exact value rounded.
// Zero is 0e+00, and the infinities +inf and -inf.
fn sci_str(f f64, n_digit int, is_f32 bool) string {
	if f != f {
		return 'nan'
	}
	f32_bits := if is_f32 { 1 } else { 0 }
	if f == 0 {
		return if 1.0 / f < 0 { '-0e+00' } else { '0e+00' }
	}
	// The largest finite f64 and f32.
	max64 := 1.7976931348623157e+308
	max32 := 3.4028234663852886e+38
	if f > max64 || f < -max64 || (is_f32 && (f > max32 || f < -max32)) {
		return if f > 0 { '+inf' } else { '-inf' }
	}
	want := if n_digit < 1 { 1 } else { n_digit + 1 }
	subnormal := if is_f32 { f > -1.1754943508222875e-38 && f < 1.1754943508222875e-38 } else { f > -2.2250738585072014e-308 && f < 2.2250738585072014e-308 }
	// The shortest decimal form, scientific or not: its significant
	// digits, and the exponent of the first one.
	shortest := C.__v_fmt_float(f, `e`, -1, 0, 0, f32_bits)
	neg := shortest[0] == `-`
	mut all := []u8{}
	mut point := -1
	mut i := if neg { 1 } else { 0 }
	for i < shortest.len && shortest[i] != `e` && shortest[i] != `E` {
		if shortest[i] == `.` {
			point = all.len
		} else {
			all << shortest[i]
		}
		i++
	}
	if point < 0 {
		point = all.len
	}
	e10 := if i < shortest.len { shortest[i + 1..].int() } else { 0 }
	mut lead := 0
	for lead < all.len - 1 && all[lead] == `0` {
		lead++
	}
	mut end := all.len
	for end > lead + 1 && all[end - 1] == `0` {
		end--
	}
	mut digits := all[lead..end].clone()
	mut exp := point - lead - 1 + e10
	if subnormal && digits.len > want {
		return C.__v_fmt_float(f, `e`, want - 1, 0, 0, f32_bits)
	}
	if digits.len > want {
		round_up := digits[want] >= `5`
		digits = digits[..want].clone()
		if round_up {
			mut k := want - 1
			for k >= 0 && digits[k] == `9` {
				digits[k] = `0`
				k--
			}
			if k >= 0 {
				digits[k]++
			} else {
				// 9.99 rounds to 10.0: one digit more, and a larger exponent.
				digits.insert(0, `1`)
				digits = digits[..want].clone()
				exp++
			}
		}
	}
	mut b := []u8{}
	if neg {
		b << `-`
	}
	b << digits[0]
	if digits.len > 1 {
		b << `.`
		b << digits[1..]
	}
	b << `e`
	b << if exp < 0 { `-` } else { `+` }
	e := if exp < 0 { -exp } else { exp }
	if e < 10 {
		b << `0`
	}
	b << e.str().bytes()
	return b.bytestr()
}

// f64_to_str returns `f` in scientific notation with at most `n_digit`
// digits after the point, see sci_str.
pub fn f64_to_str(f f64, n_digit int) string {
	return sci_str(f, n_digit, false)
}

// f32_to_str returns `f` in scientific notation with at most `n_digit`
// digits after the point, see sci_str.
pub fn f32_to_str(f f32, n_digit int) string {
	return sci_str(f64(f), n_digit, true)
}

// ftoa_64 returns `f` in scientific notation, with at most 17 digits
// after the point.
pub fn ftoa_64(f f64) string {
	return f64_to_str(f, 17)
}

// ftoa_32 returns `f` in scientific notation, with at most 8 digits
// after the point.
pub fn ftoa_32(f f32) string {
	return f32_to_str(f, 8)
}

// f64_to_str_l returns `f` in decimal notation.
pub fn f64_to_str_l(f f64) string {
	return sci_to_decimal(f64_to_str(f, 18))
}

// f32_to_str_l returns `f` in decimal notation.
pub fn f32_to_str_l(f f32) string {
	return sci_to_decimal(f32_to_str(f, 8))
}

// f64_to_str_lnd returns `f` in decimal notation with `dec_digit` digits
// after the point.
pub fn f64_to_str_lnd(f f64, dec_digit int) string {
	return C.__v_fmt_float(f, `f`, dec_digit, 0, 0, 0)
}
