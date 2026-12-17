// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module strconv

import strings

// Separator is what goes between the groups of three digits of the integer
// part of a number, and in the place of its decimal point.
pub struct Separator {
pub:
	integer string = ' '
	decimal string = '.'
}

// SeparatorOptions is a Separator, or the separator of the groups of
// digits alone, with a point for the decimal point.
pub type SeparatorOptions = string | Separator

// Numeric are the numbers that format_thousands formats.
pub type Numeric = isize | int | i8 | i16 | i32 | i64 | u8 | u16 | u32 | u64 | uint | f32 | f64

fn separator_of(sep SeparatorOptions) Separator {
	return match sep {
		string {
			Separator{
				integer: sep
				decimal: '.'
			}
		}
		Separator {
			sep
		}
	}
}

// group_digits puts `sep` between the groups of three digits of `digits`,
// from the right, when they are all decimal digits.
fn group_digits(digits string, sep string) string {
	if digits.len <= 3 || sep == '' {
		return digits
	}
	for c in digits {
		if c < `0` || c > `9` {
			return digits
		}
	}
	mut sb := strings.new_builder(digits.len + digits.len / 3 * sep.len)
	for i, c in digits {
		if i > 0 && (digits.len - i) % 3 == 0 {
			sb.write_string(sep)
		}
		sb.write_u8(c)
	}
	return sb.str()
}

// add_thousands_sep returns the number `s`, with an optional sign, decimal
// part and exponent, with separators between the groups of three digits of
// its integer part, and its decimal point replaced, as `sep` says.
pub fn add_thousands_sep(s string, sep SeparatorOptions) string {
	if s == '' {
		return s
	}
	separator := separator_of(sep)
	mut sign := ''
	mut rest := s
	if rest[0] == `-` || rest[0] == `+` {
		sign = rest[..1]
		rest = rest[1..]
	}
	mut exponent := ''
	for i, c in rest {
		if c == `e` || c == `E` {
			exponent = rest[i..]
			rest = rest[..i]
			break
		}
	}
	mut int_part := rest
	mut frac_part := ''
	dot := rest.index_u8(`.`)
	if dot >= 0 {
		int_part = rest[..dot]
		frac_part = (if separator.decimal != '' { separator.decimal } else { '.' }) +
			rest[dot + 1..]
	}
	return sign + group_digits(int_part, separator.integer) + frac_part + exponent
}

// format_thousands returns `number` in decimal notation with separators
// between the groups of three digits of its integer part, as `sep` says.
pub fn format_thousands[T Numeric](number T, sep SeparatorOptions) string {
	separator := separator_of(sep)
	$if T is f64 {
		return add_thousands_sep(f64_to_str_l_with_dot(number), separator)
	} $else $if T is f32 {
		return add_thousands_sep(f32_to_str_l(number), separator)
	} $else {
		return add_thousands_sep(number.str(), separator)
	}
}
