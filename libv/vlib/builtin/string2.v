// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the
// GPL version 3 with the GCC Runtime Library Exception.
module builtin

// is_pure_ascii returns whether all the bytes of `s` are ASCII.
pub fn (s string) is_pure_ascii() bool {
	for c in s {
		if c >= 0x80 {
			return false
		}
	}
	return true
}

// is_ascii returns whether all the bytes of `s` are printable ASCII, from
// ` ` to `~`.
pub fn (s string) is_ascii() bool {
	for c in s {
		if c < ` ` || c > `~` {
			return false
		}
	}
	return true
}

// is_identifier returns whether `s` is a letter or `_`, then letters,
// digits and `_`.
pub fn (s string) is_identifier() bool {
	if s.len == 0 || !(s[0].is_letter() || s[0] == `_`) {
		return false
	}
	for c in s[1..] {
		if !(c.is_letter() || c.is_digit() || c == `_`) {
			return false
		}
	}
	return true
}

// is_blank returns whether `s` is empty or only white space.
pub fn (s string) is_blank() bool {
	for c in s {
		if !c.is_space() {
			return false
		}
	}
	return true
}

// indent_width returns the number of white space bytes that start `s`,
// or 0 when `s` is only white space.
pub fn (s string) indent_width() int {
	for i, c in s {
		if !c.is_space() {
			return i
		}
	}
	return 0
}

// starts_with_capital returns whether `s` starts with a capital letter.
pub fn (s string) starts_with_capital() bool {
	return s.len > 0 && s[0].is_capital()
}

// is_title returns whether `s` has words, separated by spaces, and all of
// them are capitalized.
pub fn (s string) is_title() bool {
	mut words := 0
	for word in s.split(' ') {
		if word == '' {
			continue
		}
		if !word.is_capital() {
			return false
		}
		words++
	}
	return words > 0
}

// is_prefixed_number returns whether `s` is an optional sign, `0`, the
// letter `p` in either case, and at least one digit for which `digit`
// is true.
fn (s string) is_prefixed_number(p u8, digit fn (u8) bool) bool {
	mut i := 0
	if s.len > 0 && (s[0] == `-` || s[0] == `+`) {
		i++
	}
	if i + 2 >= s.len || s[i] != `0` || s[i + 1] | 32 != p {
		return false
	}
	for c in s[i + 2..] {
		if !digit(c) {
			return false
		}
	}
	return true
}

// is_hex returns whether `s` is a hexadecimal number with a 0x prefix and
// an optional sign.
pub fn (s string) is_hex() bool {
	return s.is_prefixed_number(`x`, fn (c u8) bool {
		return c.is_hex_digit()
	})
}

// is_oct returns whether `s` is an octal number with a 0o prefix and an
// optional sign.
pub fn (s string) is_oct() bool {
	return s.is_prefixed_number(`o`, fn (c u8) bool {
		return c.is_oct_digit()
	})
}

// is_bin returns whether `s` is a binary number with a 0b prefix and an
// optional sign.
pub fn (s string) is_bin() bool {
	return s.is_prefixed_number(`b`, fn (c u8) bool {
		return c.is_bin_digit()
	})
}

// contains_only returns whether all the bytes of `s` are among those of
// `chars`, which must not be empty.
pub fn (s string) contains_only(chars string) bool {
	if chars.len == 0 {
		return false
	}
	for c in s {
		if chars.index_u8(c) < 0 {
			return false
		}
	}
	return true
}

// to_lower_ascii returns `s` with its ASCII capitals made small.
pub fn (s string) to_lower_ascii() string {
	mut b := s.bytes()
	for i, c in b {
		if c >= `A` && c <= `Z` {
			b[i] = c + 32
		}
	}
	return b.bytestr()
}

// to_upper_ascii returns `s` with its small ASCII letters made capitals.
pub fn (s string) to_upper_ascii() string {
	mut b := s.bytes()
	for i, c in b {
		if c >= `a` && c <= `z` {
			b[i] = c - 32
		}
	}
	return b.bytestr()
}

// before returns what precedes the first `sub` in `s`, or `s` if it holds
// none or `sub` is empty.
pub fn (s string) before(sub string) string {
	if sub.len == 0 {
		return s
	}
	i := s.index(sub) or { return s }
	return s[..i]
}

// after returns what follows the last `sub` in `s`, or `s` if it holds
// none.
pub fn (s string) after(sub string) string {
	return s.all_after_last(sub)
}

// after_char returns what follows the first byte `sub` in `s`, or `s` if
// it holds none.
pub fn (s string) after_char(sub u8) string {
	i := s.index_u8(sub)
	if i < 0 {
		return s
	}
	return s[i + 1..]
}

// substr_or returns s[start..end], or `fallback` if the bounds are not in
// `s`; an end of max_i32 or max_i64 is the end of `s`.
pub fn (s string) substr_or(start int, end int, fallback string) string {
	e := if i64(end) == max_i64 || end == max_i32 { s.len } else { end }
	if start < 0 || start > e || e > s.len {
		return fallback
	}
	return s[start..e]
}

// substr_with_check returns s[start..end], or an error if the bounds are
// not in `s`; an end of max_i32 or max_i64 is the end of `s`.
pub fn (s string) substr_with_check(start int, end int) !string {
	e := if i64(end) == max_i64 || end == max_i32 { s.len } else { end }
	if start < 0 || start > e || e > s.len {
		return error('substr(${start}, ${e}) out of bounds (len=${s.len})')
	}
	return s[start..e]
}

// substr_unsafe returns s[start..end], which shares the bytes of `s`, or
// s[start..] where `end` is the largest 32-bit integer.
pub fn (s string) substr_unsafe(start int, end int) string {
	return if end == 2147483647 { s[start..] } else { s[start..end] }
}

// replace_char returns `s` with each byte `rep` replaced by `repeat` bytes
// `with`.  It panics if `repeat` is not positive.
pub fn (s string) replace_char(rep u8, with u8, repeat int) string {
	if repeat <= 0 {
		panic('string.replace_char(): tab length too short')
	}
	mut b := []u8{cap: s.len}
	for c in s {
		if c == rep {
			for _ in 0 .. repeat {
				b << with
			}
		} else {
			b << c
		}
	}
	return b.bytestr()
}

// normalize_tabs returns `s` with each tab replaced by `tab_len` spaces.
pub fn (s string) normalize_tabs(tab_len int) string {
	return s.replace_char(`\t`, ` `, tab_len)
}

// expand_tabs returns `s` with each tab replaced by the spaces up to the
// next multiple of `tab_len` runes since the start of its line.
pub fn (s string) expand_tabs(tab_len int) string {
	if tab_len <= 0 {
		return s
	}
	mut b := []u8{cap: s.len}
	mut column := 0
	for r in s.runes() {
		if r == `\t` {
			n := tab_len - column % tab_len
			for _ in 0 .. n {
				b << ` `
			}
			column += n
			continue
		}
		b << r.bytes()
		column = if r == `\n` || r == `\r` { 0 } else { column + 1 }
	}
	return b.bytestr()
}

// format returns `s` with each `{N}` replaced by args[N], `{{` by `{` and
// `}}` by `}`; a `{N}` without such an argument stays as it is.
pub fn (s string) format(args ...string) string {
	mut b := []u8{cap: s.len}
	mut i := 0
	for i < s.len {
		c := s[i]
		if c == `}` && i + 1 < s.len && s[i + 1] == `}` {
			b << `}`
			i += 2
			continue
		}
		if c != `{` {
			b << c
			i++
			continue
		}
		if i + 1 < s.len && s[i + 1] == `{` {
			b << `{`
			i += 2
			continue
		}
		mut j := i + 1
		mut n := 0
		mut ok := j < s.len && s[j].is_digit()
		for ok && j < s.len && s[j].is_digit() {
			d := int(s[j] - `0`)
			if n > (max_int - d) / 10 {
				ok = false
				break
			}
			n = n * 10 + d
			j++
		}
		if ok && j < s.len && s[j] == `}` {
			piece := if n < args.len { args[n] } else { s[i..j + 1] }
			b << piece.bytes()
			i = j + 1
			continue
		}
		b << c
		i++
	}
	return b.bytestr()
}

// rpad returns `s` followed by `times` copies of `value`.
pub fn (s string) rpad(value string, times int) string {
	if times <= 0 {
		return s
	}
	return s + value.repeat(times)
}

// lpad returns `times` copies of `value` followed by `s`.
pub fn (s string) lpad(value string, times int) string {
	if times <= 0 {
		return s
	}
	return value.repeat(times) + s
}

// rfill returns `s` followed by as many runes `value` as make it
// `max_len` runes long.
pub fn (s string) rfill(value rune, max_len int) string {
	n := s.runes().len
	if n >= max_len {
		return s
	}
	return s + value.str().repeat(max_len - n)
}

// lfill returns as many runes `value` followed by `s` as make it
// `max_len` runes long.
pub fn (s string) lfill(value rune, max_len int) string {
	n := s.runes().len
	if n >= max_len {
		return s
	}
	return value.str().repeat(max_len - n) + s
}

// hex returns the bytes of `s` in lower case hexadecimal.
pub fn (s string) hex() string {
	return s.bytes().hex()
}

// split_n splits `s` at `delim` into at most `n` parts, see split_nth.
pub fn (s string) split_n(delim string, n int) []string {
	return s.split_nth(delim, n)
}

// split_by_space splits `s` at white space, without empty parts.
pub fn (s string) split_by_space() []string {
	mut res := []string{}
	for word in s.split_any(' \n\t\v\f\r') {
		if word != '' {
			res << word
		}
	}
	return res
}

// rsplit splits `s` at `delim`, the last part first; an empty `delim`
// splits it into its runes.
pub fn (s string) rsplit(delim string) []string {
	return s.rsplit_nth(delim, 0)
}

// rune_ends returns the end of each of the runes of `s`; an invalid UTF-8
// sequence is a rune of one byte.
fn (s string) rune_ends() []int {
	mut ends := []int{}
	mut i := 0
	for i < s.len {
		_, n := utf8_decode(s, i)
		i += n
		ends << i
	}
	return ends
}

// rsplit_nth splits `s` at `delim`, from its end, into at most `nth` parts
// (no limit if `nth` is not positive), the last part first; the first
// part holds the rest of `s`.  An empty `delim` splits it into its runes.
pub fn (s string) rsplit_nth(delim string, nth int) []string {
	mut res := []string{}
	if delim.len == 0 {
		ends := s.rune_ends()
		for j := ends.len - 1; j >= 0; j-- {
			start := if j > 0 { ends[j - 1] } else { 0 }
			if nth > 0 && res.len == nth - 1 {
				res << s[..ends[j]]
				break
			}
			res << s[start..ends[j]]
		}
		return res
	}
	mut end := s.len
	mut i := s.len - delim.len
	for i >= 0 {
		if s[i..i + delim.len] == delim {
			if nth > 0 && res.len == nth - 1 {
				break
			}
			res << s[i + delim.len..end]
			end = i
			i -= delim.len
			continue
		}
		i--
	}
	if nth < 1 || res.len < nth {
		res << s[..end]
	}
	return res
}

// rsplit_any splits `s` at each of the runes of `delim`, the last part
// first, without the empty first part; an empty `delim` splits it into its
// runes.
pub fn (s string) rsplit_any(delim string) []string {
	if s.len == 0 {
		return []string{}
	}
	if delim.len == 0 {
		return s.rsplit('')
	}
	delims := delim.runes()
	ends := s.rune_ends()
	mut res := []string{}
	mut end := s.len
	for j := ends.len - 1; j >= 0; j-- {
		start := if j > 0 { ends[j - 1] } else { 0 }
		r, _ := utf8_decode(s, start)
		if r in delims {
			res << s[ends[j]..end]
			end = start
		}
	}
	if end > 0 {
		res << s[..end]
	}
	return res
}

// trim_indent returns the lines of `s` without the indentation that all
// those that are not blank have, and without a blank first and last line.
pub fn (s string) trim_indent() string {
	mut lines := s.split_into_lines()
	mut indent := max_int
	for line in lines {
		if !line.is_blank() && line.indent_width() < indent {
			indent = line.indent_width()
		}
	}
	if lines.len > 0 && lines[0].is_blank() {
		lines = lines[1..].clone()
	}
	if lines.len > 0 && lines[lines.len - 1].is_blank() {
		lines = lines[..lines.len - 1].clone()
	}
	mut out := []string{cap: lines.len}
	for line in lines {
		out << if line.is_blank() { line } else { line[indent..] }
	}
	return out.join('\n')
}

// strip_margin_custom returns `s` without what starts its lines up to the
// byte `del`, as strip_margin does with `|`.  The first line keeps what it
// has if it has no `del`; a line without `del` is left out up to the next
// `del`; after the last `del`, the lines are kept up to those that are
// blank at the end.  A white space `del` is taken for `|`, with a warning.
pub fn (s string) strip_margin_custom(del u8) string {
	mut sep := del
	if sep.is_space() {
		println('Warning: `strip_margin` cannot use white-space as a delimiter')
		println('    Defaulting to `|`')
		sep = `|`
	}
	mut b := []u8{cap: s.len}
	mut start := 0
	for start < s.len && s[start] != sep && s[start] != `\n` && s[start] != `\r` {
		start++
	}
	start = if start < s.len && s[start] == sep { start + 1 } else { 0 }
	mut tail_end := s.len - 1
	mut exhausted := false
	mut i := start
	for i < s.len {
		c := s[i]
		if c != `\n` && c != `\r` {
			b << c
			i++
			continue
		}
		b << c
		if c == `\r` && i + 1 < s.len && s[i + 1] == `\n` {
			b << `\n`
			i++
		}
		if !exhausted {
			mut j := i + 1
			for j < s.len && s[j] != sep {
				j++
			}
			if j < s.len {
				i = j + 1
				continue
			}
			exhausted = true
			for tail_end > i && s[tail_end] in [u8(9), 10, 13, 32] {
				tail_end--
			}
		}
		if i >= tail_end {
			break
		}
		i++
	}
	return b.bytestr()
}

// match_glob returns whether `s` matches the glob `pattern`: `*` any bytes,
// `?` any byte, `[abc]` one of the bytes listed, `[^abc]` one not listed.
pub fn (s string) match_glob(pattern string) bool {
	mut p := 0
	mut n := 0
	mut star_p := 0
	mut star_n := 0
	for p < pattern.len || n < s.len {
		if p < pattern.len {
			c := pattern[p]
			if c == `?` && n < s.len {
				p++
				n++
				continue
			}
			if c == `*` {
				star_p = p
				star_n = n + 1
				p++
				continue
			}
			if c == `[` && n < s.len {
				mut k := p + 1
				invert := k < pattern.len && pattern[k] == `^`
				if invert {
					k++
				}
				mut hit := false
				for k < pattern.len && pattern[k] != `]` {
					if pattern[k] == s[n] {
						hit = true
					}
					k++
				}
				if k < pattern.len && hit != invert {
					p = k + 1
					n++
					continue
				}
			} else if c != `?` && c != `*` && c != `[` && n < s.len && s[n] == c {
				p++
				n++
				continue
			}
		}
		if star_n > 0 && star_n <= s.len {
			p = star_p
			n = star_n
			continue
		}
		return false
	}
	return true
}

// snake_to_camel returns `s` without its `_`, and with the letter after
// each of them, and the first one, made capital.
pub fn (s string) snake_to_camel() string {
	if s.len <= 1 {
		return s
	}
	mut b := []u8{cap: s.len}
	mut upper := true
	for c in s {
		if c == `_` {
			upper = true
			continue
		}
		b << if upper && c >= `a` && c <= `z` { c - 32 } else { c }
		upper = false
	}
	return b.bytestr()
}

// camel_to_snake returns `s` in lower case, with `_` where a word starts
// with a capital, as the official builtin module does: a run of capitals
// is a word of its own, but for its last one when a small letter follows
// it.
pub fn (s string) camel_to_snake() string {
	if s.len <= 1 {
		return s.to_lower_ascii()
	}
	lower := fn (c u8) u8 {
		return if c.is_capital() { c + 32 } else { c }
	}
	small := fn (s string, i int) bool {
		return i < s.len && s[i].is_letter() && !s[i].is_capital()
	}
	mut b := []u8{cap: 2 * s.len}
	b << lower(s[0])
	if !s[0].is_capital() && s[1].is_capital() && s[0] != `_` && s.len > 2
		&& !s[2].is_capital() {
		b << `_`
	}
	b << lower(s[1])
	mut prev_upper := s[1].is_capital()
	mut prev_boundary := false
	for i := 2; i < s.len; i++ {
		c := s[i]
		upper := c.is_capital()
		mut boundary := false
		if upper && prev_upper && s[i - 2].is_capital() && small(s, i + 1) {
			if b[b.len - 1] != `_` {
				b << `_`
			}
			boundary = true
		}
		skip_digit := c.is_digit() && prev_upper && !small(s, i + 1) && small(s, i + 2)
		if c != `_` && ((upper && !prev_upper) || (!upper && prev_upper
			&& s[i - 2].is_capital() && !prev_boundary && !skip_digit)) {
			if b[b.len - 1] != `_` {
				b << `_`
			}
		}
		b << lower(c)
		prev_upper = upper
		prev_boundary = boundary
	}
	return b.bytestr()
}

// utf32_code returns the code point of the UTF-8 sequence `s`, or 0 if it
// is longer than 4 bytes.
pub fn (s string) utf32_code() int {
	if s.len > 4 {
		return 0
	}
	return int(s.bytes().utf8_to_utf32() or { return 0 })
}

// RunesIterator gives the runes of a string one by one, for
// string.runes_iterator.
pub struct RunesIterator {
mut:
	s string
	i int
}

// runes_iterator returns an iterator over the runes of `s`, for `for r in
// s.runes_iterator() {`.
pub fn (s string) runes_iterator() RunesIterator {
	return RunesIterator{
		s: s
	}
}

// next returns the next rune, or none at the end; an invalid UTF-8
// sequence is U+FFFD.
pub fn (mut ri RunesIterator) next() ?rune {
	if ri.i >= ri.s.len {
		return none
	}
	r, n := utf8_decode(ri.s, ri.i)
	ri.i += n
	return r
}

// join_lines returns the strings of `s` joined by newlines.
pub fn (s []string) join_lines() string {
	return s.join('\n')
}

// u8_array returns the bytes that the hexadecimal (0x) or binary (0b)
// number `s` stands for, most significant first, or none if it is no such
// number; `_` are left out.
pub fn (s string) u8_array() []u8 {
	mut t := s.replace('_', '').to_lower_ascii()
	if t.starts_with('0x') {
		t = t[2..]
		if t.len == 0 || !t.contains_only('0123456789abcdef') {
			return []u8{}
		}
		if t.len % 2 == 1 {
			t = '0' + t
		}
		mut res := []u8{len: t.len / 2}
		for i in 0 .. res.len {
			res[i] = u8(digit_value(t[2 * i]) * 16 + digit_value(t[2 * i + 1]))
		}
		return res
	}
	if t.starts_with('0b') {
		t = t[2..]
		if t.len == 0 || !t.contains_only('01') {
			return []u8{}
		}
		if t.len % 8 != 0 {
			t = '0'.repeat(8 - t.len % 8) + t
		}
		mut res := []u8{len: t.len / 8}
		for i in 0 .. res.len {
			mut v := u8(0)
			for c in t[8 * i..8 * i + 8] {
				v = v << 1 | (c - `0`)
			}
			res[i] = v
		}
		return res
	}
	return []u8{}
}

// parse_uint_code returns the value of the unsigned number `s` in `base`,
// fitting in `bit_size` bits, and 0, or an error code: -2 a wrong bit
// size, -3 an overflow, or a positive syntax error.  As with the official
// strconv module, base 0 takes the base after a 0x, 0o or 0b prefix, or 8
// after a leading 0, or 10, and `_` may separate digits.
fn parse_uint_code(s string, base_ int, bit_size_ int) (u64, int) {
	if s.len == 0 {
		return u64(0), 1
	}
	mut base := base_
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
	mut bit_size := bit_size_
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

// parse_uint returns the unsigned number `s` in `base` (0 for the base of
// its prefix), fitting in `bit_size` bits (0 for int), as strconv.parse_uint
// does.
pub fn (s string) parse_uint(base int, bit_size int) !u64 {
	n, code := parse_uint_code(s, base, bit_size)
	match code {
		0 {}
		-2 { return error('common_parse_uint: wrong bit size ${bit_size} for ${s}') }
		-3 { return error('common_parse_uint: integer overflow ${s}') }
		else { return error('common_parse_uint: syntax error ${s}') }
	}
	if base != 0 && s.contains_u8(`_`) {
		return error('common_parse_uint: syntax error ${s}')
	}
	return n
}

// parse_int returns the signed number `s` in `base` (0 for the base of its
// prefix), fitting in `bit_size` bits (0 for int), as strconv.parse_int
// does: a value that fits in the unsigned range of `bit_size` bits but not
// in the signed one is cut to the nearest.
pub fn (s string) parse_int(base int, bit_size_ int) !i64 {
	if s.len == 0 {
		return error('common_parse_int: syntax error ${s}')
	}
	bit_size := if bit_size_ == 0 { int(sizeof(int)) * 8 } else { bit_size_ }
	neg := s[0] == `-`
	digits := if s[0] == `-` || s[0] == `+` { s[1..] } else { s }
	un, code := parse_uint_code(digits, base, bit_size)
	match code {
		0 {}
		-2 { return error('common_parse_uint: wrong bit size ${bit_size} for ${digits}') }
		-3 { return error('common_parse_uint: integer overflow ${digits}') }
		else { return error('common_parse_uint: syntax error ${digits}') }
	}
	if base != 0 && s.contains_u8(`_`) {
		return error('common_parse_uint: syntax error ${s}')
	}
	if un == 0 {
		return i64(0)
	}
	cutoff := u64(1) << u64(bit_size - 1)
	if !neg && un >= cutoff {
		return i64(cutoff - 1)
	}
	if neg && un > cutoff {
		return -i64(cutoff)
	}
	return if neg { -i64(un) } else { i64(un) }
}
