// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module strconv

import strings

// The formatting of numbers and strings in fields, as the official strconv
// module does it for its v_sprintf and string interpolation.

// Align_text is where text goes in a field wider than it.
pub enum Align_text {
	right = 0
	left
	center
}

// BF_param describes the field of a formatted number or string.
pub struct BF_param {
pub mut:
	pad_ch       u8   = u8(` `) // the character that fills the field
	len0         int  = -1      // the width of the field, -1 for none
	len1         int  = 6       // the digits after the point of floats
	positive     bool = true    // whether the number is not negative
	sign_flag    bool       // whether a + goes before positive numbers
	align        Align_text = .right
	rm_tail_zero bool // whether the zeros at the end of floats go
}

// format_str returns `s` in a field of `p.len0` columns, filled with
// `p.pad_ch` before or after it as `p.align` says; centred text gets no
// filling.  The columns of `s` are those of utf8_str_visible_length.
pub fn format_str(s string, p BF_param) string {
	mut sb := strings.new_builder(s.len + 8)
	format_str_sb(s, p, mut sb)
	return sb.str()
}

// format_str_sb writes `s` in a field to `sb`, like format_str.
pub fn format_str_sb(s string, p BF_param, mut sb strings.Builder) {
	fill := if p.len0 > 0 { p.len0 - utf8_str_visible_length(s) } else { 0 }
	if p.align == .right {
		for _ in 0 .. fill {
			sb.write_u8(p.pad_ch)
		}
	}
	sb.write_string(s)
	if p.align == .left {
		for _ in 0 .. fill {
			sb.write_u8(p.pad_ch)
		}
	}
}

// format_dec_sb writes the decimal digits of `d` in a field to `res`, with
// a minus sign if `p.positive` is false, and a plus sign if `p.sign_flag`
// says so.  A field filled with zeros has its sign before them.
pub fn format_dec_sb(d u64, p BF_param, mut res strings.Builder) {
	sign := if !p.positive {
		`-`
	} else if p.sign_flag {
		`+`
	} else {
		u8(0)
	}
	fill := p.len0 - dec_digits(d) - (if sign != 0 { 1 } else { 0 })
	mut signed := false
	if p.align == .right {
		if p.pad_ch == `0` && sign != 0 {
			res.write_u8(sign)
			signed = true
		}
		for _ in 0 .. fill {
			res.write_u8(p.pad_ch)
		}
	}
	if sign != 0 && !signed {
		res.write_u8(sign)
	}
	mut buf := [20]u8{}
	mut n := 0
	mut x := d
	for {
		buf[n] = u8(x % 10) + `0`
		n++
		x /= 10
		if x == 0 {
			break
		}
	}
	for n > 0 {
		n--
		res.write_u8(buf[n])
	}
	if p.align == .left {
		for _ in 0 .. fill {
			res.write_u8(p.pad_ch)
		}
	}
}

// float_bits returns the bits of `f`.
fn float_bits(f f64) u64 {
	b := Float64u{
		f: f
	}
	return unsafe { b.u }
}

// format_has_sign_bit tells whether `x` has its sign bit set, which -0.0
// and some NaNs have too.
fn format_has_sign_bit(x f64) bool {
	return float_bits(x) >> 63 != 0
}

// fabs returns `x` without its sign bit.
fn fabs(x f64) f64 {
	return if format_has_sign_bit(x) { -x } else { x }
}

// is_special tells whether `f` is an infinity or a NaN.
fn is_special(f f64) bool {
	return (float_bits(f) >> 52) & 0x7ff == 0x7ff
}

// exact_decimal_digits writes to `buf` the exact decimal digits of the
// magnitude of the finite `f`, without leading zeros, and returns their
// number and the power of ten that they are multiplied by.  The value is a
// binary mantissa times a power of two: a positive power of two multiplies
// the mantissa, and a negative one, 2^-k = 5^k / 10^k, multiplies it by
// 5^k.  The product is computed in limbs of nine decimal digits.
fn exact_decimal_digits(f f64, mut buf [768]u8) (int, int) {
	u := float_bits(f)
	biased := int((u >> 52) & 0x7ff)
	mut mant := u & 0x000f_ffff_ffff_ffff
	mut e2 := -1074
	if biased != 0 {
		mant |= u64(1) << 52
		e2 = biased - 1075
	}
	if mant == 0 {
		buf[0] = `0`
		return 1, 0
	}
	for e2 < 0 && mant & 1 == 0 {
		mant >>= 1
		e2++
	}
	base := u64(1_000_000_000)
	mut limbs := [96]u64{}
	mut n := 0
	for mant > 0 {
		limbs[n] = mant % base
		mant /= base
		n++
	}
	mut left := if e2 < 0 { -e2 } else { e2 }
	for left > 0 {
		// 5^13 and 2^29 keep a limb times them within 64 bits.
		step := if e2 < 0 {
			if left > 13 { 13 } else { left }
		} else {
			if left > 29 { 29 } else { left }
		}
		mul := if e2 < 0 { pow_u64(5, step) } else { u64(1) << step }
		mut carry := u64(0)
		for i in 0 .. n {
			p := limbs[i] * mul + carry
			limbs[i] = p % base
			carry = p / base
		}
		for carry > 0 {
			limbs[n] = carry % base
			carry /= base
			n++
		}
		left -= step
	}
	mut count := 0
	for i := n - 1; i >= 0; i-- {
		width := if i == n - 1 { dec_digits(limbs[i]) } else { 9 }
		mut part := limbs[i]
		for j := count + width - 1; j >= count; j-- {
			buf[j] = u8(part % 10) + `0`
			part /= 10
		}
		count += width
	}
	return count, if e2 < 0 { e2 } else { 0 }
}

fn pow_u64(b u64, e int) u64 {
	mut r := u64(1)
	for _ in 0 .. e {
		r *= b
	}
	return r
}

// exact_decimal returns the exact digits of `f` and their power of ten.
fn exact_decimal(f f64) (string, int) {
	mut buf := [768]u8{}
	n, e := exact_decimal_digits(f, mut buf)
	return buf[..n].bytestr(), e
}

// round_to_integer returns the digits `digits` times 10^`e` rounded to an
// integer, half up.
fn round_to_integer(digits string, e int) string {
	if e >= 0 {
		return digits + '0'.repeat(e)
	}
	keep := digits.len + e
	if keep < 0 {
		return '0'
	}
	up := digits[keep] >= `5`
	if keep == 0 {
		return if up { '1' } else { '0' }
	}
	mut r := digits[..keep].bytes()
	if up {
		mut i := r.len - 1
		for i >= 0 && r[i] == `9` {
			r[i] = `0`
			i--
		}
		if i < 0 {
			return '1' + r.bytestr()
		}
		r[i]++
	}
	return r.bytestr()
}

// exact_float_fixed returns `f` in decimal notation with `precision`
// digits after the point: its exact value rounded half up.  Infinities and
// NaNs are as f64_to_str has them.
fn exact_float_fixed(f f64, precision int) string {
	if is_special(f) {
		return f64_to_str(f, 17)
	}
	prec := if precision > 0 { precision } else { 0 }
	digits, e := exact_decimal(f)
	mut n := round_to_integer(digits, e + prec)
	if n.len <= prec {
		n = '0'.repeat(prec + 1 - n.len) + n
	}
	mag := if prec == 0 { n } else { n[..n.len - prec] + '.' + n[n.len - prec..] }
	return if format_has_sign_bit(f) { '-' + mag } else { mag }
}

// exact_float_scientific returns `f` in scientific notation with
// `precision` digits after the point: its exact value rounded half up.
// Infinities and NaNs are as f64_to_str has them.
fn exact_float_scientific(f f64, precision int) string {
	if is_special(f) {
		return f64_to_str(f, 17)
	}
	prec := if precision > 0 { precision } else { 0 }
	digits, e := exact_decimal(f)
	mut exp := digits.len + e - 1
	mut n := round_to_integer(digits, prec + 1 - digits.len)
	if n.len > prec + 1 {
		// 9.99 became 10.0
		exp++
		n = n[..prec + 1]
	}
	mag := if prec == 0 { n } else { n[..1] + '.' + n[1..] }
	exp_abs := if exp < 0 { -exp } else { exp }
	exp_text := (if exp < 0 { 'e-' } else { 'e+' }) + (if exp_abs < 10 { '0' } else { '' }) +
		exp_abs.str()
	return (if format_has_sign_bit(f) { '-' } else { '' }) + mag + exp_text
}

// format_float_magnitude puts the digits `magnitude` of a number in its
// field, with the sign that `p` says.
fn format_float_magnitude(magnitude string, p BF_param) string {
	digits_ := if p.rm_tail_zero { remove_tail_zeros(magnitude) } else { magnitude }
	sign := if !p.positive {
		'-'
	} else if p.sign_flag {
		'+'
	} else {
		''
	}
	fill := p.len0 - digits_.len - sign.len
	pad := if fill > 0 { p.pad_ch.ascii_str().repeat(fill) } else { '' }
	if p.align == .left {
		return sign + digits_ + pad
	}
	if p.pad_ch == `0` {
		return sign + pad + digits_
	}
	return pad + sign + digits_
}

// f64_to_str_lnd1 returns `f` in decimal notation with `dec_digit` digits
// after the point, the exact value of `f` rounded half up.
pub fn f64_to_str_lnd1(f f64, dec_digit int) string {
	return exact_float_fixed(f, dec_digit)
}

// format_fl returns the magnitude of `f` in decimal notation with `p.len1`
// digits after the point, the exact value rounded half up, in a field with
// the sign of `p`.
pub fn format_fl(f f64, p BF_param) string {
	return format_float_magnitude(exact_float_fixed(fabs(f), p.len1), p)
}

// format_es returns the magnitude of `f` in scientific notation with
// `p.len1` digits after the point, the exact value rounded half up, in a
// field with the sign of `p`.
pub fn format_es(f f64, p BF_param) string {
	return format_float_magnitude(exact_float_scientific(fabs(f), p.len1), p)
}

// format_fl_sb writes `f` to `sb` like format_fl, except that a field
// filled with zeros has the sign before them.
pub fn format_fl_sb(f f64, p BF_param, mut sb strings.Builder) {
	if is_special(f) {
		sb.write_string(format_fl(f, p))
		return
	}
	prec := if p.len1 > 0 { p.len1 } else { 0 }
	mut buf := [768]u8{}
	mut n, e := exact_decimal_digits(f, mut buf)
	// The digits that go are rounded away, half up.
	mut zeros_after := e + prec
	if zeros_after < 0 {
		keep := n + zeros_after
		if keep <= 0 {
			buf[0] = if keep == 0 && buf[0] >= `5` { `1` } else { `0` }
			n = 1
		} else {
			up := buf[keep] >= `5`
			n = keep
			if up {
				mut i := n - 1
				for i >= 0 && buf[i] == `9` {
					buf[i] = `0`
					i--
				}
				if i >= 0 {
					buf[i]++
				} else {
					buf[0] = `1`
					buf[n] = `0`
					n++
				}
			}
		}
		zeros_after = 0
	}
	mut frac := prec
	if p.rm_tail_zero {
		if n == 1 && buf[0] == `0` {
			frac = 0
		} else {
			mut tail := zeros_after
			for i := n - 1; i >= 0 && buf[i] == `0`; i-- {
				tail++
			}
			frac = if tail < prec { prec - tail } else { 0 }
		}
	}
	int_digits := if n + zeros_after > prec { n + zeros_after - prec } else { 1 }
	lead := int_digits + prec - n - zeros_after
	sign_len := if !p.positive || p.sign_flag { 1 } else { 0 }
	fill := p.len0 - int_digits - (if frac > 0 { frac + 1 } else { 0 }) - sign_len
	if p.align != .left && p.pad_ch != `0` {
		for _ in 0 .. fill {
			sb.write_u8(p.pad_ch)
		}
	}
	if !p.positive {
		sb.write_u8(`-`)
	} else if p.sign_flag {
		sb.write_u8(`+`)
	}
	if p.align != .left && p.pad_ch == `0` {
		for _ in 0 .. fill {
			sb.write_u8(p.pad_ch)
		}
	}
	for i in 0 .. int_digits + frac {
		if i == int_digits {
			sb.write_u8(`.`)
		}
		k := i - lead
		sb.write_u8(if k >= 0 && k < n { buf[k] } else { `0` })
	}
	if p.align == .left {
		for _ in 0 .. fill {
			sb.write_u8(p.pad_ch)
		}
	}
}

// f64_to_str_pad returns `f` in scientific notation with `n_digit` digits
// after the point: the shortest decimal digits that convert back to `f`,
// rounded half up, or followed by zeros.  Subnormal numbers have their
// exact value rounded instead.
pub fn f64_to_str_pad(f f64, n_digit int) string {
	return pad_sci(f, n_digit, false)
}

// f32_to_str_pad returns `f` in scientific notation with `n_digit` digits
// after the point, like f64_to_str_pad.
pub fn f32_to_str_pad(f f32, n_digit int) string {
	return pad_sci(f64(f), n_digit, true)
}

fn pad_sci(f f64, n_digit int, is_f32 bool) string {
	if is_special(f) {
		return sci_str(f, n_digit, is_f32)
	}
	mag := fabs(f)
	if mag == 0 {
		sign := if format_has_sign_bit(f) { '-' } else { '' }
		return sign + '0' + (if n_digit > 0 { '.' + '0'.repeat(n_digit) } else { '' }) +
			'e+00'
	}
	if mag < (if is_f32 { 1.1754943508222875e-38 } else { 2.2250738585072014e-308 }) {
		return exact_float_scientific(f, n_digit)
	}
	s := sci_str(f, n_digit, is_f32)
	if n_digit <= 0 {
		return s
	}
	e := s.index_u8(`e`)
	dot := s.index_u8(`.`)
	have := if dot < 0 { 0 } else { e - dot - 1 }
	if have >= n_digit {
		return s
	}
	return s[..e] + (if dot < 0 { '.' } else { '' }) + '0'.repeat(n_digit - have) + s[e..]
}
