// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module strconv

// is_print returns whether `r` is printable, as Go has it: a letter, mark,
// number, punctuation or symbol of Unicode 15.0, or the ASCII space.
pub fn is_print(r rune) bool {
	if r < 0 || u32(r) > 0x10ffff {
		return false
	}
	c := u32(r)
	// The last range that starts at or before `c`.
	mut lo := 0
	mut hi := print_ranges.len / 2
	for lo < hi {
		mid := (lo + hi) / 2
		if print_ranges[2 * mid] <= c {
			lo = mid + 1
		} else {
			hi = mid
		}
	}
	return lo > 0 && c <= print_ranges[2 * (lo - 1) + 1]
}

// is_graphic returns whether `r` is graphic, as Go has it: printable, or a
// space of category Zs.
pub fn is_graphic(r rune) bool {
	return is_print(r) || u32(r) in graphic_spaces
}

// valid_rune returns whether `r` is a Unicode scalar value.
fn valid_rune(r rune) bool {
	return (r >= 0 && r < 0xd800) || (r > 0xdfff && r <= 0x10ffff)
}

// decode_rune returns the rune of the UTF-8 sequence at `s[i..]` and its
// length, or U+FFFD and 1 for an invalid one.
fn decode_rune(s string, i int) (rune, int) {
	c := s[i]
	if c < 0x80 {
		return rune(c), 1
	}
	n := if c >= 0xc2 && c < 0xe0 {
		2
	} else if c >= 0xe0 && c < 0xf0 {
		3
	} else if c >= 0xf0 && c < 0xf5 {
		4
	} else {
		0
	}
	if n == 0 || i + n > s.len {
		return rune(0xfffd), 1
	}
	lo, hi := match c {
		0xe0 { u8(0xa0), u8(0xbf) }
		0xed { u8(0x80), u8(0x9f) }
		0xf0 { u8(0x90), u8(0xbf) }
		0xf4 { u8(0x80), u8(0x8f) }
		else { u8(0x80), u8(0xbf) }
	}
	if s[i + 1] < lo || s[i + 1] > hi {
		return rune(0xfffd), 1
	}
	mut r := rune(c & (u8(0x7f) >> u8(n)))
	for k in 1 .. n {
		if s[i + k] & 0xc0 != 0x80 {
			return rune(0xfffd), 1
		}
		r = r << 6 | rune(s[i + k] & 0x3f)
	}
	return r, n
}

const lower_hex = '0123456789abcdef'

// hex_digits appends the `n` low hexadecimal digits of `v` to `b`.
fn hex_digits(mut b []u8, v u32, n int) {
	for k := n - 1; k >= 0; k-- {
		b << lower_hex[int((v >> u32(4 * k)) & 0xf)]
	}
}

// escape_rune appends `r` to `b` as Go writes it between `quote`: as it
// is, if it is printable (and ASCII with `ascii`, or else graphic with
// `graphic`), or escaped.
fn escape_rune(mut b []u8, r rune, quote u8, ascii bool, graphic bool) {
	if r == rune(quote) || r == `\\` {
		b << `\\`
		b << u8(r)
		return
	}
	if ascii {
		if r < 0x80 && is_print(r) {
			b << u8(r)
			return
		}
	} else if is_print(r) || (graphic && is_graphic(r)) {
		b << r.str().bytes()
		return
	}
	match r {
		7 { b << `\\` b << `a` }
		8 { b << `\\` b << `b` }
		12 { b << `\\` b << `f` }
		10 { b << `\\` b << `n` }
		13 { b << `\\` b << `r` }
		9 { b << `\\` b << `t` }
		11 { b << `\\` b << `v` }
		else {
			if r < ` ` || r == 0x7f {
				b << `\\`
				b << `x`
				hex_digits(mut b, u32(r), 2)
				return
			}
			c := if valid_rune(r) { u32(r) } else { u32(0xfffd) }
			if c < 0x10000 {
				b << `\\`
				b << `u`
				hex_digits(mut b, c, 4)
			} else {
				b << `\\`
				b << `U`
				hex_digits(mut b, c, 8)
			}
		}
	}
}

// quote_with returns `s` between double quotes, escaped as escape_rune
// does; an invalid UTF-8 byte is written as \x and its value.
fn quote_with(s string, ascii bool, graphic bool) string {
	mut b := []u8{cap: s.len + 2}
	b << `"`
	mut i := 0
	for i < s.len {
		r, n := decode_rune(s, i)
		if n == 1 && r == 0xfffd && s[i] >= 0x80 {
			b << `\\`
			b << `x`
			hex_digits(mut b, u32(s[i]), 2)
		} else {
			escape_rune(mut b, r, `"`, ascii, graphic)
		}
		i += n
	}
	b << `"`
	return b.bytestr()
}

// quote_rune_with returns `r` between single quotes, escaped as
// escape_rune does; an invalid code point is U+FFFD.
fn quote_rune_with(r rune, ascii bool, graphic bool) string {
	mut b := []u8{cap: 8}
	b << `'`
	escape_rune(mut b, if valid_rune(r) { r } else { rune(0xfffd) }, `'`, ascii, graphic)
	b << `'`
	return b.bytestr()
}

// quote returns `s` as a Go string literal between double quotes, with
// escapes for control characters and the runes that is_print rejects.
pub fn quote(s string) string {
	return quote_with(s, false, false)
}

// quote_to_ascii returns `s` as a Go string literal, with escapes for all
// the runes that are not printable ASCII.
pub fn quote_to_ascii(s string) string {
	return quote_with(s, true, false)
}

// quote_to_graphic returns `s` as a Go string literal, with escapes for
// the runes that is_graphic rejects.
pub fn quote_to_graphic(s string) string {
	return quote_with(s, false, true)
}

// quote_rune returns `r` as a Go rune literal between single quotes.
pub fn quote_rune(r rune) string {
	return quote_rune_with(r, false, false)
}

// quote_rune_to_ascii returns `r` as a Go rune literal, escaped unless it
// is printable ASCII.
pub fn quote_rune_to_ascii(r rune) string {
	return quote_rune_with(r, true, false)
}

// quote_rune_to_graphic returns `r` as a Go rune literal, escaped unless
// is_graphic accepts it.
pub fn quote_rune_to_graphic(r rune) string {
	return quote_rune_with(r, false, true)
}

// append_quote appends quote(s) to `dst`.
pub fn append_quote(mut dst []u8, s string) {
	dst << quote(s).bytes()
}

// append_quote_to_ascii appends quote_to_ascii(s) to `dst`.
pub fn append_quote_to_ascii(mut dst []u8, s string) {
	dst << quote_to_ascii(s).bytes()
}

// append_quote_to_graphic appends quote_to_graphic(s) to `dst`.
pub fn append_quote_to_graphic(mut dst []u8, s string) {
	dst << quote_to_graphic(s).bytes()
}

// append_quote_rune appends quote_rune(r) to `dst`.
pub fn append_quote_rune(mut dst []u8, r rune) {
	dst << quote_rune(r).bytes()
}

// append_quote_rune_to_ascii appends quote_rune_to_ascii(r) to `dst`.
pub fn append_quote_rune_to_ascii(mut dst []u8, r rune) {
	dst << quote_rune_to_ascii(r).bytes()
}

// append_quote_rune_to_graphic appends quote_rune_to_graphic(r) to `dst`.
pub fn append_quote_rune_to_graphic(mut dst []u8, r rune) {
	dst << quote_rune_to_graphic(r).bytes()
}

// can_backquote returns whether `s` can be a Go raw string literal as it
// is: it holds no control character but tab, no backquote, no DEL, no
// invalid UTF-8 and no byte order mark.
pub fn can_backquote(s string) bool {
	mut i := 0
	for i < s.len {
		r, n := decode_rune(s, i)
		i += n
		if n > 1 {
			if r == 0xfeff {
				return false
			}
			continue
		}
		if r == 0xfffd || (r < ` ` && r != `\t`) || r == `\`` || r == 0x7f {
			return false
		}
	}
	return true
}

// UnquoteCharResult is what unquote_char returns: the character, whether
// it is a rune to write in UTF-8 rather than a byte, and the rest of the
// string.
pub struct UnquoteCharResult {
pub:
	value     rune
	multibyte bool
	tail      string
}

// syntax_error is the only error of unquoting, as Go's strconv.ErrSyntax.
fn syntax_error() IError {
	return error('strconv: invalid syntax')
}

// hex_value returns the value of the hexadecimal digit `c`, or -1.
fn hex_value(c u8) int {
	return match c {
		`0`...`9` { int(c - `0`) }
		`a`...`f` { int(c - `a`) + 10 }
		`A`...`F` { int(c - `A`) + 10 }
		else { -1 }
	}
}

// unquote_char decodes the first character of the string literal body
// `s`, escape sequences included, as Go's strconv.UnquoteChar does.
// `quote` is the quote of the literal: an unescaped one ends it, and only
// its escape is accepted, of `'` and `"`; with another byte, neither.
pub fn unquote_char(s string, quote u8) !UnquoteCharResult {
	if s.len == 0 {
		return syntax_error()
	}
	c := s[0]
	if c == quote && (quote == `'` || quote == `"`) {
		return syntax_error()
	}
	if c >= 0x80 {
		r, n := decode_rune(s, 0)
		return UnquoteCharResult{r, true, s[n..]}
	}
	if c != `\\` {
		return UnquoteCharResult{rune(c), false, s[1..]}
	}
	if s.len <= 1 {
		return syntax_error()
	}
	e := s[1]
	mut rest := s[2..]
	mut value := rune(0)
	mut multibyte := false
	match e {
		`a` { value = 7 }
		`b` { value = 8 }
		`f` { value = 12 }
		`n` { value = 10 }
		`r` { value = 13 }
		`t` { value = 9 }
		`v` { value = 11 }
		`x`, `u`, `U` {
			n := match e {
				`x` { 2 }
				`u` { 4 }
				else { 8 }
			}
			if rest.len < n {
				return syntax_error()
			}
			mut v := u32(0)
			for j in 0 .. n {
				h := hex_value(rest[j])
				if h < 0 {
					return syntax_error()
				}
				v = v << 4 | u32(h)
			}
			rest = rest[n..]
			if e != `x` {
				if !valid_rune(rune(v)) || v > 0x10ffff {
					return syntax_error()
				}
				multibyte = true
			}
			value = rune(v)
		}
		`0`...`7` {
			if rest.len < 2 {
				return syntax_error()
			}
			mut v := int(e - `0`)
			for j in 0 .. 2 {
				d := int(rest[j]) - int(`0`)
				if d < 0 || d > 7 {
					return syntax_error()
				}
				v = v << 3 | d
			}
			rest = rest[2..]
			if v > 255 {
				return syntax_error()
			}
			value = rune(v)
		}
		`\\` {
			value = `\\`
		}
		`'`, `"` {
			if e != quote {
				return syntax_error()
			}
			value = rune(e)
		}
		else {
			return syntax_error()
		}
	}
	return UnquoteCharResult{value, multibyte, rest}
}

// unquote_prefix returns what the literal at the start of `s` stands for,
// or with !unescape the literal itself, and the end of the literal, as
// Go's strconv does.
fn unquote_prefix(s string, unescape bool) !(string, int) {
	if s.len < 2 {
		return syntax_error()
	}
	quote := s[0]
	close := s[1..].index_u8(quote)
	if close < 0 {
		return syntax_error()
	}
	end := close + 2
	if quote == `\`` {
		if !unescape {
			return s[..end], end
		}
		return s[1..end - 1].replace('\r', ''), end
	}
	if quote != `"` && quote != `'` {
		return syntax_error()
	}
	body := s[1..end - 1]
	if !body.contains_u8(`\\`) && !body.contains_u8(`\n`) {
		mut valid := false
		if quote == `"` {
			valid = true
			mut i := 0
			for i < body.len {
				r, n := decode_rune(body, i)
				if r == 0xfffd && n == 1 {
					valid = false
					break
				}
				i += n
			}
		} else if body.len > 0 {
			r, n := decode_rune(body, 0)
			valid = n == body.len && !(r == 0xfffd && n == 1)
		}
		if valid {
			return if unescape { body } else { s[..end] }, end
		}
	}
	mut b := []u8{}
	mut i := 1
	for i < s.len && s[i] != quote {
		if s[i] == `\n` {
			return syntax_error()
		}
		res := unquote_char(s[i..], quote) or { return syntax_error() }
		if res.value < 0x80 || !res.multibyte {
			b << u8(res.value)
		} else {
			b << res.value.str().bytes()
		}
		i = s.len - res.tail.len
		if quote == `'` {
			break
		}
	}
	if i >= s.len || s[i] != quote {
		return syntax_error()
	}
	return if unescape { b.bytestr() } else { s[..i + 1] }, i + 1
}

// quoted_prefix returns the Go string or rune literal that starts `s`, as
// it is, quotes included.
pub fn quoted_prefix(s string) !string {
	lit, _ := unquote_prefix(s, false) or { return syntax_error() }
	return lit
}

// unquote returns the string that the Go string or rune literal `s`
// stands for: between single quotes, one character; between double
// quotes, with escape sequences; between backquotes, as it is, but for
// carriage returns.
pub fn unquote(s string) !string {
	out, end := unquote_prefix(s, true) or { return syntax_error() }
	if end != s.len {
		return syntax_error()
	}
	return out
}
