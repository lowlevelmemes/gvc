// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module strconv

import strings

// What v_sprintf is reading in its format.
enum SpecState {
	text // plain text
	flags // the flags after a %
	width_start // where the width may begin
	width // in the width
	prec_start // after the point of the precision
	prec // in the precision
	verb // the length modifiers and the conversion
	done // after a conversion: the settings go back to their defaults
}

// The settings of a conversion.
struct Spec {
mut:
	sign  bool       // + flag
	blank bool       // ` ` flag
	alt   bool       // # flag
	align Align_text = .right
	pad   u8         = ` `
	width int        = -1
	prec  int        = -1
	mod1  u8         = `0` // the length modifiers, h or l, or `0` for none
	mod2  u8         = `0`
}

// v_printf prints `str` with the conversions in it done, as v_sprintf does.
@[unsafe]
pub fn v_printf(str string, pt ...voidptr) {
	print(unsafe { v_sprintf(str, ...pt) })
}

// v_sprintf returns `str` with its conversions done, as C's sprintf does,
// with the arguments `pt`, which point to their values: integers narrower
// than int and f32 are passed as int and f64.  The conversions are %d and
// %i, %u, %x and %X, %o, %b, %c, %f and %F, %e and %E, %g and %G, %s, %q,
// %t for a bool, and %p, with the flags + - 0 # ' and space, a width, a
// precision, which %.*s takes from an argument, and the length modifiers h,
// hh and l.  %% is a %.  A conversion that it does not know is left as it
// is, and still takes an argument.  It panics when the conversions do not
// take as many arguments as there are.
@[unsafe]
pub fn v_sprintf(str string, pt ...voidptr) string {
	mut res := strings.new_builder(str.len + pt.len * 16)
	mut state := SpecState.text
	mut sp := Spec{}
	mut start := 0
	mut arg := 0
	mut i := 0
	for i < str.len {
		if state == .done {
			sp = Spec{}
			state = .text
			continue
		}
		ch := str[i]
		match state {
			.text {
				if ch == `%` {
					state = .flags
					start = i
				} else {
					res.write_u8(ch)
				}
				i++
				continue
			}
			.flags {
				next := if i + 1 < str.len { str[i + 1] } else { `0` }
				match ch {
					`%` {
						res.write_u8(ch)
						state = .text
						i++
						continue
					}
					`c` {
						sprintf_check(arg, pt.len)
						mut r := rune(unsafe { *(&int(pt[arg])) })
						if r > 0x10ffff || (r >= 0xd800 && r <= 0xdfff) {
							r = 0xfffd
						}
						res.write_rune(r)
						arg++
						state = .done
						i++
						continue
					}
					`p` {
						sprintf_check(arg, pt.len)
						res.write_string('0x')
						res.write_string(ptr_str(unsafe { pt[arg] }))
						arg++
						state = .done
						i++
						continue
					}
					`+` {
						sp.sign = true
						i++
						continue
					}
					`-` {
						sp.align = .left
						sp.pad = ` `
						i++
						continue
					}
					`0` {
						if sp.align == .right {
							sp.pad = `0`
						}
						i++
						continue
					}
					` ` {
						sp.blank = true
						i++
						continue
					}
					`'` {
						i++
						continue
					}
					`#` {
						sp.alt = true
						i++
						continue
					}
					`.` {
						if next >= `1` && next <= `9` {
							state = .prec_start
							i++
							continue
						}
					}
					else {}
				}
				state = .width_start
				continue
			}
			.width_start {
				if ch >= `1` && ch <= `9` {
					sp.width = int(ch - `0`)
					state = .width
					i++
				} else if ch == `.` {
					state = .prec_start
					i++
				} else {
					state = .verb
				}
				continue
			}
			.width {
				if ch >= `0` && ch <= `9` {
					sp.width = sp.width * 10 + int(ch - `0`)
					i++
				} else if ch == `.` {
					state = .prec_start
					i++
				} else {
					state = .verb
				}
				continue
			}
			.prec_start {
				if ch == `*` && i + 1 < str.len && str[i + 1] == `s` {
					sprintf_check(arg, pt.len)
					sp.prec = unsafe { *(&int(pt[arg])) }
					arg++
					state = .verb
					i++
				} else if ch >= `0` && ch <= `9` {
					sp.prec = int(ch - `0`)
					state = .prec
					i++
				} else {
					state = .verb
				}
				continue
			}
			.prec {
				if ch >= `0` && ch <= `9` {
					sp.prec = sp.prec * 10 + int(ch - `0`)
					i++
				} else {
					state = .verb
				}
				continue
			}
			.verb {
				if ch == `h` || ch == `l` {
					if sp.mod1 == `0` {
						sp.mod1 = ch
					} else {
						sp.mod2 = ch
					}
					i++
					continue
				}
				if sprintf_verb(mut res, ch, sp, pt, arg) {
					arg++
					state = .done
					i++
					continue
				}
			}
			.done {}
		}
		// A conversion that is not known: written back from its %.
		mut k := i - 1
		for k > 0 && str[k] != `%` {
			k--
		}
		res.write_string(str[k..i + 1])
		arg++
		state = .done
		i++
	}
	if state != .text && state != .done {
		// The format ends in a conversion.
		res.write_string(str[start..])
	}
	if arg != pt.len {
		panic_n2('% conversion specifiers number mismatch (expected %, given args)', arg, pt.len)
	}
	return res.str()
}

fn sprintf_check(idx int, len int) {
	if idx >= len {
		panic_n2('% conversion specifiers number mismatch (expected %, given args)', idx + 1, len)
	}
}

// sprintf_int returns the signed integer at `p`, as wide as the length
// modifiers of `sp` say.
fn sprintf_int(p voidptr, sp Spec) i64 {
	x := unsafe { *(&int(p)) }
	return match sp.mod1 {
		`h` {
			if sp.mod2 == `h` { i64(i8(x)) } else { i64(i16(x)) }
		}
		`l` {
			unsafe { *(&i64(p)) }
		}
		else {
			i64(x)
		}
	}
}

// sprintf_uint returns the unsigned integer at `p`, as wide as the length
// modifiers of `sp` say: without one, 32 bits.
fn sprintf_uint(p voidptr, sp Spec) u64 {
	x := unsafe { *(&int(p)) }
	return match sp.mod1 {
		`h` {
			if sp.mod2 == `h` { u64(u8(x)) } else { u64(u16(x)) }
		}
		`l` {
			unsafe { *(&u64(p)) }
		}
		else {
			u64(u32(x))
		}
	}
}

// sprintf_blank writes the blank of the ` ` flag, when it goes before a
// number, and returns the width that is left for the number.
fn sprintf_blank(mut res strings.Builder, blank bool, width int) int {
	if !blank {
		return width
	}
	res.write_u8(` `)
	return width - 1
}

// sprintf_alt returns the `digits` of %x, %X, %o or %b with the prefix of
// the # flag: none for zero, else 0x, 0X, 0b or 0, with the zeros that fill
// a field of `zero_width` between the prefix and the digits.
fn sprintf_alt(verb u8, digits string, zero_width int) string {
	if digits.bytes().all(it == `0`) {
		return digits
	}
	prefix := match verb {
		`x` { '0x' }
		`X` { '0X' }
		`b` { '0b' }
		else { '0' }
	}
	zeros := zero_width - prefix.len - digits.len
	return prefix + (if zeros > 0 { '0'.repeat(zeros) } else { '' }) + digits
}

// sprintf_str_prec returns the first `prec` runes of `s`, all of them for a
// negative `prec`.
fn sprintf_str_prec(s string, prec int) string {
	if prec < 0 {
		return s
	}
	mut n := 0
	for _ in 0 .. prec {
		if n >= s.len {
			break
		}
		n += utf8_char_len(s[n])
	}
	return if n >= s.len { s } else { s[..n] }
}

fn str_param(sp Spec, pad u8) BF_param {
	return BF_param{
		pad_ch:    pad
		len0:      sp.width
		len1:      0
		positive:  true
		sign_flag: false
		align:     sp.align
	}
}

// sprintf_verb does the conversion `verb` of the argument `pt[arg]`, and
// tells whether it knows the conversion.
fn sprintf_verb(mut res strings.Builder, verb u8, sp Spec, pt []voidptr, arg int) bool {
	match verb {
		`d`, `i` {
			sprintf_check(arg, pt.len)
			x := sprintf_int(pt[arg], sp)
			positive := x >= 0
			mag := if positive { u64(x) } else { u64(0) - u64(x) }
			width := sprintf_blank(mut res, sp.blank && positive && !sp.sign, sp.width)
			res.write_string(format_dec_old(mag,
				pad_ch:    sp.pad
				len0:      width
				len1:      0
				positive:  positive
				sign_flag: sp.sign
				align:     sp.align
			))
		}
		`u` {
			sprintf_check(arg, pt.len)
			res.write_string(format_dec_old(sprintf_uint(pt[arg], sp),
				pad_ch:    sp.pad
				len0:      sp.width
				len1:      0
				positive:  true
				sign_flag: sp.sign
				align:     sp.align
			))
		}
		`x`, `X` {
			sprintf_check(arg, pt.len)
			mut s := sprintf_hex(pt[arg], sp)
			if verb == `X` {
				s = s.to_upper()
			}
			if sp.alt {
				s = sprintf_alt(verb, s, if sp.pad == `0` { sp.width } else { 0 })
			}
			res.write_string(format_str(s, str_param(sp, sp.pad)))
		}
		`o`, `b` {
			sprintf_check(arg, pt.len)
			mut s := format_uint(sprintf_uint(pt[arg], sp), if verb == `o` { 8 } else { 2 })
			if sp.alt {
				s = sprintf_alt(verb, s, if sp.pad == `0` { sp.width } else { 0 })
			}
			res.write_string(format_str(s, str_param(sp, sp.pad)))
		}
		`f`, `F`, `e`, `E`, `g`, `G` {
			sprintf_check(arg, pt.len)
			x := unsafe { *(&f64(pt[arg])) }
			positive := !format_has_sign_bit(x)
			width := sprintf_blank(mut res, sp.blank && positive && !sp.sign, sp.width)
			mut p := BF_param{
				pad_ch:    sp.pad
				len0:      width
				positive:  positive
				sign_flag: sp.sign
				align:     sp.align
			}
			lower := u8(verb | 0x20)
			mut s := ''
			if lower == `g` {
				p.len1 = if sp.prec >= 0 { sp.prec + 1 } else { 6 }
				p.rm_tail_zero = true
				m := fabs(x)
				s = if m == 0.0 || (m < 999_999.0 && m >= 0.00001) {
					format_fl_old(x, p)
				} else {
					format_es_old(x, p)
				}
			} else {
				p.len1 = if sp.prec >= 0 { sp.prec } else { 6 }
				s = if lower == `f` { format_fl_old(x, p) } else { format_es_old(x, p) }
			}
			res.write_string(if verb == lower { s } else { s.to_upper() })
		}
		`s` {
			sprintf_check(arg, pt.len)
			s := sprintf_str_prec(unsafe { *(&string(pt[arg])) }, sp.prec)
			res.write_string(format_str(s, str_param(sp, ` `)))
		}
		`q` {
			sprintf_check(arg, pt.len)
			res.write_string(format_str(quote(unsafe { *(&string(pt[arg])) }), str_param(sp,
				` `)))
		}
		`t` {
			sprintf_check(arg, pt.len)
			b := unsafe { *(&u8(pt[arg])) }
			res.write_string(format_str(if b != 0 { 'true' } else { 'false' }, str_param(sp,
				` `)))
		}
		else {
			return false
		}
	}
	return true
}

// sprintf_hex returns the hexadecimal digits of the integer at `p`, as wide
// as the length modifiers of `sp` say: negative numbers in two's
// complement.
fn sprintf_hex(p voidptr, sp Spec) string {
	x := unsafe { *(&int(p)) }
	return match sp.mod1 {
		`h` {
			if sp.mod2 == `h` { i8(x).hex() } else { i16(x).hex() }
		}
		`l` {
			y := unsafe { *(&i64(p)) }
			y.hex()
		}
		else {
			x.hex()
		}
	}
}

// compose_number puts the digits `digits` of a number in the field of `p`,
// with its sign, which a field filled with zeros has before them.
fn compose_number(digits string, p BF_param) string {
	mut res := strings.new_builder(if p.len0 > digits.len { p.len0 + 1 } else { digits.len + 1 })
	mut s := digits
	mut sign_width := 0
	if p.pad_ch == `0` {
		if !p.positive {
			res.write_u8(`-`)
			sign_width = 1
		} else if p.sign_flag {
			res.write_u8(`+`)
			sign_width = 1
		}
	} else if !p.positive {
		s = '-' + digits
	} else if p.sign_flag {
		s = '+' + digits
	}
	fill := p.len0 - s.len - sign_width
	if p.align == .right {
		for _ in 0 .. fill {
			res.write_u8(p.pad_ch)
		}
	}
	res.write_string(s)
	if p.align == .left {
		for _ in 0 .. fill {
			res.write_u8(p.pad_ch)
		}
	}
	return res.str()
}

// format_dec_old returns the decimal digits of `d` in the field of `p`,
// with a minus sign if `p.positive` is false, and a plus sign if
// `p.sign_flag` says so.
pub fn format_dec_old(d u64, p BF_param) string {
	return compose_number(d.str(), p)
}

// format_fl_old returns the magnitude of `f` in decimal notation with
// `p.len1` digits after the point, the exact value rounded half up, in the
// field of `p`, with its sign.
pub fn format_fl_old(f f64, p BF_param) string {
	mut fs := f64_to_str_lnd1(fabs(f), p.len1)
	if p.rm_tail_zero {
		fs = remove_tail_zeros_old(fs)
	}
	return compose_number(fs, p)
}

// format_es_old returns the magnitude of `f` in scientific notation with
// `p.len1` digits after the point, as f64_to_str_pad has them, in the field
// of `p`, with its sign.
fn format_es_old(f f64, p BF_param) string {
	mut fs := f64_to_str_pad(fabs(f), p.len1)
	if p.rm_tail_zero {
		fs = remove_tail_zeros_old(fs)
	}
	return compose_number(fs, p)
}

// remove_tail_zeros_old removes the zeros at the end of the digits after
// the point of `s`, and the point if no digit is left after it, and leaves
// its exponent, if any.
fn remove_tail_zeros_old(s string) string {
	mut dot := -1
	mut zeros_from := -1
	mut prev := u8(0)
	mut i := 0
	for i < s.len {
		c := s[i]
		if c == `.` {
			dot = i
		} else if dot >= 0 {
			if c == `0` && prev != `0` {
				zeros_from = i
			} else if c >= `1` && c <= `9` {
				zeros_from = -1
			} else if c == `e` {
				break
			}
		}
		prev = c
		i++
	}
	mut r := s
	if zeros_from > 0 {
		r = if zeros_from == dot + 1 { s[..dot] + s[i..] } else { s[..zeros_from] + s[i..] }
	}
	return if r.len > 0 && r[r.len - 1] == `.` { r[..r.len - 1] } else { r }
}
