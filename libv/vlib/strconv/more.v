// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module strconv

// atou_common parses the decimal `s`, with an optional `+` and `_`
// between digits, as a number of at most `max`.
fn atou_common(s string, max u64) !u64 {
	if s == '' {
		return error('strconv.atou: parsing "": empty string')
	}
	if s[0] == `-` {
		return error('strconv.atou: parsing "${s}": negative value')
	}
	start := if s[0] == `+` { 1 } else { 0 }
	if s.len - start < 1 {
		return error('strconv.atou: parsing "${s}": no number after sign')
	}
	if s[start] == `_` || s[s.len - 1] == `_` {
		return error('strconv.atou: parsing "${s}": values cannot start or end with underscores')
	}
	mut x := u64(0)
	mut underscore := false
	for c in s[start..] {
		if c == `_` {
			if underscore {
				return error('strconv.atou: parsing "${s}": consecutives underscores are not allowed')
			}
			underscore = true
			continue
		}
		underscore = false
		if c < `0` || c > `9` {
			return error('strconv.atou: parsing "${s}": invalid radix 10 character')
		}
		d := u64(c - `0`)
		if x > max / 10 || x * 10 > max - d {
			return error('strconv.atou: parsing "${s}": integer overflow')
		}
		x = x * 10 + d
	}
	return x
}

// atou8 parses the decimal `s` as an u8.
pub fn atou8(s string) !u8 {
	return u8(atou_common(s, max_u8)!)
}

// atou16 parses the decimal `s` as an u16.
pub fn atou16(s string) !u16 {
	return u16(atou_common(s, max_u16)!)
}

// atou32 parses the decimal `s` as an u32.
pub fn atou32(s string) !u32 {
	return u32(atou_common(s, max_u32)!)
}

// atou64 parses the decimal `s` as an u64.
pub fn atou64(s string) !u64 {
	return atou_common(s, max_u64)!
}

// parse_bool parses `s` as a boolean: 1, t, T, true, TRUE or True, and 0,
// f, F, false, FALSE or False.
pub fn parse_bool(s string) !bool {
	match s {
		'1', 't', 'T', 'true', 'TRUE', 'True' { return true }
		'0', 'f', 'F', 'false', 'FALSE', 'False' { return false }
		else { return error('strconv: ParseBool: parsing "${s}": invalid syntax') }
	}
}

// format_bool returns 'true' or 'false'.
pub fn format_bool(b bool) string {
	return if b { 'true' } else { 'false' }
}

// dec_digits returns the number of decimal digits of `n`.
pub fn dec_digits(n u64) int {
	mut d := 1
	mut x := n
	for x >= 10 {
		x /= 10
		d++
	}
	return d
}

// write_dec_u writes `n` in decimal to `buf`, and returns the number of
// bytes written, or -1 if they do not fit.
pub fn write_dec_u(n u64, mut buf []u8) int {
	nd := dec_digits(n)
	if buf.len < nd {
		return -1
	}
	mut x := n
	for i := nd - 1; i >= 0; i-- {
		buf[i] = u8(`0` + x % 10)
		x /= 10
	}
	return nd
}

// write_dec writes `n` in decimal to `buf`, and returns the number of
// bytes written, or -1 if they do not fit.
pub fn write_dec(n i64, mut buf []u8) int {
	if n >= 0 {
		return write_dec_u(u64(n), mut buf)
	}
	mag := u64(0) - u64(n)
	if buf.len < dec_digits(mag) + 1 {
		return -1
	}
	nd := dec_digits(mag)
	buf[0] = `-`
	mut x := mag
	for i := nd; i >= 1; i-- {
		buf[i] = u8(`0` + x % 10)
		x /= 10
	}
	return nd + 1
}

// remove_tail_zeros returns the number `s` without the zeros at the end of
// its fraction, and without its point if nothing is left after it.
pub fn remove_tail_zeros(s string) string {
	mut i := 0
	for i < s.len && s[i] != `-` && s[i] != `+` && (s[i] < `0` || s[i] > `9`) {
		i++
	}
	if i < s.len && (s[i] == `-` || s[i] == `+`) {
		i++
	}
	for i < s.len && s[i] >= `0` && s[i] <= `9` {
		i++
	}
	mut out := s[..i]
	if i < s.len && s[i] == `.` {
		mut j := i + 1
		mut last := i
		for j < s.len && s[j] >= `0` && s[j] <= `9` {
			if s[j] != `0` {
				last = j
			}
			j++
		}
		if last > i {
			out += s[i..last + 1]
		}
		i = j
	}
	if i < s.len {
		out += s[i..]
	}
	return out
}

// fxx_to_str_l_parse returns the scientific `s` in decimal notation, with
// `.0` after an integer.
pub fn fxx_to_str_l_parse(s string) string {
	return sci_to_decimal(s)
}

// fxx_to_str_l_parse_with_dot returns the scientific `s` in decimal
// notation, with `.0` after an integer.
pub fn fxx_to_str_l_parse_with_dot(s string) string {
	return sci_to_decimal(s)
}

// sci_to_decimal returns the number `s` of scientific notation in decimal
// notation, as the official strconv module does: with all the digits of
// `s`, and `.0` after an integer.
fn sci_to_decimal(s string) string {
	if s == 'inf' || (s.len > 2 && (s[0] == `n` || s[1] == `i`)) {
		return s
	}
	mut neg := false
	mut digits := []u8{}
	mut point := -1
	mut i := 0
	for i < s.len {
		c := s[i]
		i++
		if c == `-` {
			neg = true
		} else if c == `+` {
		} else if c >= `0` && c <= `9` {
			digits << c
		} else if c == `.` {
			point = digits.len
		} else if c == `e` {
			break
		} else {
			return 'Float conversion error!!'
		}
	}
	if point < 0 {
		point = digits.len
	}
	mut exp := 0
	mut exp_neg := false
	if i < s.len && (s[i] == `-` || s[i] == `+`) {
		exp_neg = s[i] == `-`
		i++
	}
	for i < s.len {
		exp = exp * 10 + int(s[i] - `0`)
		i++
	}
	if exp_neg {
		exp = -exp
	}
	// The decimal point moves by the exponent.
	p := point + exp
	mut b := []u8{}
	if neg {
		b << `-`
	}
	if p <= 0 {
		b << `0`
		b << `.`
		for _ in 0 .. -p {
			b << `0`
		}
		b << digits
	} else if p >= digits.len {
		b << digits
		for _ in digits.len .. p {
			b << `0`
		}
		b << `.`
		b << `0`
	} else {
		b << digits[..p]
		b << `.`
		b << digits[p..]
	}
	return b.bytestr()
}

$if !nofloat ? {
	// f64_to_str_l_with_dot returns `f` in decimal notation, with `.0` after
	// an integer.
	pub fn f64_to_str_l_with_dot(f f64) string {
		return sci_to_decimal(f64_to_str(f, 18))
	}

	// f32_to_str_l_with_dot returns `f` in decimal notation, with `.0` after
	// an integer.
	pub fn f32_to_str_l_with_dot(f f32) string {
		return sci_to_decimal(f32_to_str(f, 8))
	}

	// ftoa_long_64 returns `f` in decimal notation.
	pub fn ftoa_long_64(f f64) string {
		return f64_to_str_l(f)
	}

	// ftoa_long_32 returns `f` in decimal notation.
	pub fn ftoa_long_32(f f32) string {
		return f32_to_str_l(f)
	}
}
