// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the
// GPL version 3 with the GCC Runtime Library Exception.
module builtin

fn C.__v_string_from_bytes(p voidptr, n int) string
fn C.__v_string_free(s &string)
fn C.__v_string_new_len(n int) string
fn C.__v_string_hash(s string) u64
fn C.__v_string_cmp(a string, b string) i32
fn C.__v_string_to_upper(s string) string
fn C.__v_string_runes(s string) []rune
fn C.__v_string_bytes(s string) []u8
fn C.__v_string_from_cstr(s &char) string
fn C.__v_utf8_char_len(c u8) int
fn C.__v_alloc(n int) voidptr
fn C.__v_alloc_noscan(n int) voidptr
fn C.__v_free(p voidptr)
fn C.__v_memdup(p voidptr, n int) voidptr
fn C.__v_realloc(p voidptr, old int, n int) voidptr

// free frees the bytes of a string that is not a literal, and leaves it
// empty, as the official builtin module's string.free does.
@[unsafe]
pub fn (s &string) free() {
	C.__v_string_free(s)
}

// tos creates a V string from a pointer and a length, without copying.
@[unsafe]
pub fn tos(s &u8, len int) string {
	return string{
		str:    s
		len:    len
		is_lit: 0
	}
}

// tos_clone copies a zero terminated C string into a new V string.
@[unsafe]
pub fn tos_clone(s &u8) string {
	unsafe {
		return C.__v_string_from_cstr(&char(s)).clone()
	}
}

// tos2 and tos3 make strings from zero terminated C strings.
@[unsafe]
pub fn tos2(s &u8) string {
	return C.__v_string_from_cstr(&char(s))
}

@[unsafe]
pub fn tos3(s &char) string {
	return C.__v_string_from_cstr(s)
}

// cstring_to_vstring copies a zero terminated C string.
@[unsafe]
pub fn cstring_to_vstring(s &char) string {
	return C.__v_string_from_cstr(s).clone()
}

// vstring returns a V string from a zero terminated C string, without copying.
@[unsafe]
pub fn (s &u8) vstring() string {
	return C.__v_string_from_cstr(&char(s))
}

@[unsafe]
pub fn (s &u8) vstring_with_len(len int) string {
	return unsafe { tos(s, len) }
}

@[unsafe]
pub fn (s &char) vstring() string {
	return C.__v_string_from_cstr(s)
}

@[unsafe]
pub fn (s &char) vstring_with_len(len int) string {
	return unsafe { tos(&u8(s), len) }
}

// malloc allocates n bytes.  As with the official V compiler, it takes an
// isize, to which more integer types convert implicitly than to int.
@[unsafe]
pub fn malloc(n isize) &u8 {
	return &u8(C.__v_alloc(n))
}

@[unsafe]
pub fn malloc_noscan(n int) &u8 {
	return &u8(C.__v_alloc_noscan(n))
}

@[unsafe]
pub fn vcalloc(n int) &u8 {
	return &u8(C.__v_alloc(n))
}

@[unsafe]
pub fn vcalloc_noscan(n int) &u8 {
	return &u8(C.__v_alloc_noscan(n))
}

@[unsafe]
pub fn realloc_data(old &u8, old_size int, new_size int) &u8 {
	return &u8(C.__v_realloc(old, old_size, new_size))
}

@[unsafe]
pub fn v_realloc(b &u8, n int) &u8 {
	return &u8(C.__v_realloc(b, 0, n))
}

// free frees memory allocated with malloc.
@[unsafe]
pub fn free(p voidptr) {
	C.__v_free(p)
}

@[unsafe]
pub fn memdup(src voidptr, n int) voidptr {
	return C.__v_memdup(src, n)
}

@[unsafe]
pub fn vmemcpy(dest voidptr, const_src voidptr, n int) voidptr {
	unsafe {
		mut d := &u8(dest)
		s := &u8(const_src)
		for i in 0 .. n {
			d[i] = s[i]
		}
	}
	return dest
}

@[unsafe]
pub fn vmemmove(dest voidptr, const_src voidptr, n int) voidptr {
	unsafe {
		mut d := &u8(dest)
		s := &u8(const_src)
		if voidptr(d) < voidptr(s) {
			for i in 0 .. n {
				d[i] = s[i]
			}
		} else {
			mut i := n - 1
			for i >= 0 {
				d[i] = s[i]
				i--
			}
		}
	}
	return dest
}

@[unsafe]
pub fn vmemset(s voidptr, c int, n int) voidptr {
	unsafe {
		mut d := &u8(s)
		for i in 0 .. n {
			d[i] = u8(c)
		}
	}
	return s
}

@[unsafe]
pub fn vmemcmp(const_s1 voidptr, const_s2 voidptr, n int) int {
	unsafe {
		a := &u8(const_s1)
		b := &u8(const_s2)
		for i in 0 .. n {
			if a[i] != b[i] {
				return int(a[i]) - int(b[i])
			}
		}
	}
	return 0
}

// clone returns an independent copy of the string.
pub fn (s string) clone() string {
	if s.len == 0 {
		return ''
	}
	return C.__v_string_from_bytes(s.str, s.len)
}

// str returns the string itself.
pub fn (s string) str() string {
	return s
}

// hash returns a hash of the string's bytes.
pub fn (s string) hash() int {
	return int(C.__v_string_hash(s))
}

// bytes returns the bytes of the string as a new array.
pub fn (s string) bytes() []u8 {
	return C.__v_string_bytes(s)
}

// runes returns the Unicode code points of the string.
pub fn (s string) runes() []rune {
	return C.__v_string_runes(s)
}

// len_utf8 returns the number of characters (code points).
pub fn (s string) len_utf8() int {
	mut n := 0
	mut i := 0
	for i < s.len {
		i += C.__v_utf8_char_len(s[i])
		n++
	}
	return n
}

// index returns the position of the first occurrence of `p`, or -1.
pub fn (s string) index(p string) ?int {
	i := s.index_(p)
	if i < 0 {
		return none
	}
	return i
}

// index_ returns the position of the first occurrence of `p`, or -1.
pub fn (s string) index_(p string) int {
	if p.len > s.len {
		return -1
	}
	if p.len == 0 {
		return 0
	}
	first := p[0]
	for i := 0; i <= s.len - p.len; i++ {
		if s[i] != first {
			continue
		}
		mut j := 1
		for j < p.len && s[i + j] == p[j] {
			j++
		}
		if j == p.len {
			return i
		}
	}
	return -1
}

// index_after returns the position of `p` at or after `start`, or -1.
pub fn (s string) index_after(p string, start int) ?int {
	i := s.index_after_(p, start)
	if i < 0 {
		return none
	}
	return i
}

pub fn (s string) index_after_(p string, start int) int {
	mut st := start
	if st < 0 {
		st = 0
	}
	if p.len > s.len - st {
		return -1
	}
	for i := st; i <= s.len - p.len; i++ {
		mut j := 0
		for j < p.len && s[i + j] == p[j] {
			j++
		}
		if j == p.len {
			return i
		}
	}
	return -1
}

// last_index returns the position of the last occurrence of `p`.
pub fn (s string) last_index(p string) ?int {
	i := s.last_index_(p)
	if i < 0 {
		return none
	}
	return i
}

pub fn (s string) last_index_(p string) int {
	if p.len > s.len {
		return -1
	}
	mut i := s.len - p.len
	for i >= 0 {
		mut j := 0
		for j < p.len && s[i + j] == p[j] {
			j++
		}
		if j == p.len {
			return i
		}
		i--
	}
	return -1
}

// index_u8 returns the position of the byte `c`, or -1.
pub fn (s string) index_u8(c u8) int {
	for i in 0 .. s.len {
		if s[i] == c {
			return i
		}
	}
	return -1
}

pub fn (s string) last_index_u8(c u8) int {
	mut i := s.len - 1
	for i >= 0 {
		if s[i] == c {
			return i
		}
		i--
	}
	return -1
}

// index_any returns the position of any byte of `chars`, or -1.
pub fn (s string) index_any(chars string) int {
	for i in 0 .. s.len {
		for j in 0 .. chars.len {
			if s[i] == chars[j] {
				return i
			}
		}
	}
	return -1
}

// contains reports whether `substr` occurs in the string.
pub fn (s string) contains(substr string) bool {
	return s.index_(substr) >= 0
}

// contains_any reports whether any byte of `chars` occurs in the string.
pub fn (s string) contains_any(chars string) bool {
	return s.index_any(chars) >= 0
}

pub fn (s string) contains_u8(c u8) bool {
	return s.index_u8(c) >= 0
}

// contains_any_substr reports whether any of `substrs` occurs.
pub fn (s string) contains_any_substr(substrs []string) bool {
	for sub in substrs {
		if s.contains(sub) {
			return true
		}
	}
	return false
}

// starts_with reports whether the string begins with `p`.
pub fn (s string) starts_with(p string) bool {
	if p.len > s.len {
		return false
	}
	for i in 0 .. p.len {
		if s[i] != p[i] {
			return false
		}
	}
	return true
}

// ends_with reports whether the string ends with `p`.
pub fn (s string) ends_with(p string) bool {
	if p.len > s.len {
		return false
	}
	off := s.len - p.len
	for i in 0 .. p.len {
		if s[off + i] != p[i] {
			return false
		}
	}
	return true
}

// count returns the number of non overlapping occurrences of `substr`.
pub fn (s string) count(substr string) int {
	if s.len == 0 || substr.len == 0 || substr.len > s.len {
		return 0
	}
	mut n := 0
	mut i := 0
	for {
		i = s.index_after_(substr, i)
		if i < 0 {
			return n
		}
		i += substr.len
		n++
	}
	return n
}

// substr returns the bytes from `start` up to `end`.
pub fn (s string) substr(start int, end int) string {
	return s[start..end]
}

// substr_ni returns s[start..end] with negative indexes allowed.
pub fn (s string) substr_ni(start int, end int) string {
	return s#[start..end]
}

fn is_space(c u8) bool {
	return c == ` ` || c == `\t` || c == `\n` || c == `\r` || c == `\v` || c == `\f`
}

// trim_space removes white space at both ends.
pub fn (s string) trim_space() string {
	mut a := 0
	mut b := s.len
	for a < b && is_space(s[a]) {
		a++
	}
	for b > a && is_space(s[b - 1]) {
		b--
	}
	if a == 0 && b == s.len {
		return s
	}
	return s[a..b]
}

pub fn (s string) trim_space_left() string {
	mut a := 0
	for a < s.len && is_space(s[a]) {
		a++
	}
	return s[a..]
}

pub fn (s string) trim_space_right() string {
	mut b := s.len
	for b > 0 && is_space(s[b - 1]) {
		b--
	}
	return s[..b]
}

// trim removes the bytes of `cutset` at both ends.
pub fn (s string) trim(cutset string) string {
	mut a := 0
	mut b := s.len
	for a < b && cutset.contains_u8(s[a]) {
		a++
	}
	for b > a && cutset.contains_u8(s[b - 1]) {
		b--
	}
	return s[a..b]
}

pub fn (s string) trim_left(cutset string) string {
	mut a := 0
	for a < s.len && cutset.contains_u8(s[a]) {
		a++
	}
	return s[a..]
}

pub fn (s string) trim_right(cutset string) string {
	mut b := s.len
	for b > 0 && cutset.contains_u8(s[b - 1]) {
		b--
	}
	return s[..b]
}

// trim_string_left removes the prefix `str` if present.
pub fn (s string) trim_string_left(str string) string {
	if s.starts_with(str) {
		return s[str.len..]
	}
	return s
}

pub fn (s string) trim_string_right(str string) string {
	if s.ends_with(str) {
		return s[..s.len - str.len]
	}
	return s
}

pub fn (s string) trim_prefix(str string) string {
	return s.trim_string_left(str)
}

pub fn (s string) trim_suffix(str string) string {
	return s.trim_string_right(str)
}

fn (s string) is_ascii_only() bool {
	for i in 0 .. s.len {
		if s[i] >= 0x80 {
			return false
		}
	}
	return true
}

// to_upper returns the string in upper case.
pub fn (s string) to_upper() string {
	if s.is_ascii_only() {
		return C.__v_string_to_upper(s)
	}
	mut rs := s.runes()
	for i in 0 .. rs.len {
		rs[i] = rs[i].to_upper()
	}
	return rs.string()
}

// to_lower returns the string in lower case.
pub fn (s string) to_lower() string {
	if !s.is_ascii_only() {
		mut rs := s.runes()
		for i in 0 .. rs.len {
			rs[i] = rs[i].to_lower()
		}
		return rs.string()
	}
	mut b := s.bytes()
	for i in 0 .. b.len {
		if b[i] >= `A` && b[i] <= `Z` {
			b[i] += 32
		}
	}
	return b.bytestr()
}

pub fn (s string) is_upper() bool {
	for i in 0 .. s.len {
		if s[i] >= `a` && s[i] <= `z` {
			return false
		}
	}
	return true
}

pub fn (s string) is_lower() bool {
	for i in 0 .. s.len {
		if s[i] >= `A` && s[i] <= `Z` {
			return false
		}
	}
	return true
}

// capitalize upper cases the first byte.
pub fn (s string) capitalize() string {
	if s.len == 0 {
		return ''
	}
	return s[0..1].to_upper() + s[1..]
}

pub fn (s string) uncapitalize() string {
	if s.len == 0 {
		return ''
	}
	return s[0..1].to_lower() + s[1..]
}

pub fn (s string) is_capital() bool {
	if s.len == 0 || !(s[0] >= `A` && s[0] <= `Z`) {
		return false
	}
	for i in 1 .. s.len {
		if s[i] >= `A` && s[i] <= `Z` {
			return false
		}
	}
	return true
}

// title capitalizes every word.
pub fn (s string) title() string {
	words := s.split(' ')
	mut tit := []string{}
	for word in words {
		tit << word.capitalize()
	}
	return tit.join(' ')
}

// repeat returns the string repeated `count` times.
pub fn (s string) repeat(count int) string {
	if count <= 0 {
		return ''
	}
	mut parts := []string{len: count, init: s}
	return parts.join('')
}

// reverse returns the string with its bytes reversed.
pub fn (s string) reverse() string {
	mut b := []u8{len: s.len}
	for i in 0 .. s.len {
		b[i] = s[s.len - 1 - i]
	}
	return b.bytestr()
}

// replace replaces all occurrences of `rep` with `with`.
pub fn (s string) replace(rep string, with string) string {
	if s.len == 0 || rep.len == 0 || rep.len > s.len {
		return s
	}
	mut parts := []string{}
	mut i := 0
	for {
		j := s.index_after_(rep, i)
		if j < 0 {
			break
		}
		parts << s[i..j]
		i = j + rep.len
	}
	if parts.len == 0 {
		return s
	}
	parts << s[i..]
	return parts.join(with)
}

// replace_once replaces the first occurrence of `rep` with `with`.
pub fn (s string) replace_once(rep string, with string) string {
	j := s.index_(rep)
	if j < 0 || rep.len == 0 {
		return s
	}
	return s[..j] + with + s[j + rep.len..]
}

// replace_each replaces pairs of strings: [from1, to1, from2, to2, ...].
pub fn (s string) replace_each(vals []string) string {
	mut r := s
	mut i := 0
	for i + 1 < vals.len {
		r = r.replace(vals[i], vals[i + 1])
		i += 2
	}
	return r
}

// split splits the string at every `delim`.
pub fn (s string) split(delim string) []string {
	return s.split_nth(delim, 0)
}

// split_nth splits into at most `nth` parts (0: no limit).
pub fn (s string) split_nth(delim string, nth int) []string {
	mut res := []string{}
	if delim.len == 0 {
		mut i := 0
		for i < s.len {
			if nth > 0 && res.len == nth - 1 {
				res << s[i..]
				return res
			}
			n := C.__v_utf8_char_len(s[i])
			res << s[i..i + n]
			i += n
		}
		return res
	}
	mut start := 0
	for {
		if nth > 0 && res.len == nth - 1 {
			break
		}
		j := s.index_after_(delim, start)
		if j < 0 {
			break
		}
		res << s[start..j]
		start = j + delim.len
	}
	res << s[start..]
	return res
}

// split_any splits at any of the bytes of `delim`.
pub fn (s string) split_any(delim string) []string {
	mut res := []string{}
	mut start := 0
	for i in 0 .. s.len {
		if delim.contains_u8(s[i]) {
			if i > start {
				res << s[start..i]
			}
			start = i + 1
		}
	}
	if start < s.len {
		res << s[start..]
	}
	return res
}

// split_into_lines splits at line endings (\n or \r\n).
pub fn (s string) split_into_lines() []string {
	mut res := []string{}
	if s.len == 0 {
		return res
	}
	mut start := 0
	for i in 0 .. s.len {
		if s[i] == `\n` {
			mut end := i
			if end > start && s[end - 1] == `\r` {
				end--
			}
			res << s[start..end]
			start = i + 1
		}
	}
	if start < s.len {
		mut end := s.len
		if s[end - 1] == `\r` {
			end--
		}
		res << s[start..end]
	}
	return res
}

// fields splits at runs of white space.
pub fn (s string) fields() []string {
	mut res := []string{}
	mut start := -1
	for i in 0 .. s.len {
		if is_space(s[i]) {
			if start >= 0 {
				res << s[start..i]
				start = -1
			}
		} else if start < 0 {
			start = i
		}
	}
	if start >= 0 {
		res << s[start..]
	}
	return res
}

// all_before returns the part before the first `sub`.
pub fn (s string) all_before(sub string) string {
	pos := s.index_(sub)
	if pos < 0 {
		return s
	}
	return s[..pos]
}

pub fn (s string) all_before_last(sub string) string {
	pos := s.last_index_(sub)
	if pos < 0 {
		return s
	}
	return s[..pos]
}

pub fn (s string) all_after(sub string) string {
	pos := s.index_(sub)
	if pos < 0 {
		return s
	}
	return s[pos + sub.len..]
}

pub fn (s string) all_after_last(sub string) string {
	pos := s.last_index_(sub)
	if pos < 0 {
		return s
	}
	return s[pos + sub.len..]
}

pub fn (s string) all_after_first(sub string) string {
	return s.all_after(sub)
}

// find_between returns the part between `start` and `end`.
pub fn (s string) find_between(start string, end string) string {
	a := s.index_(start)
	if a < 0 {
		return ''
	}
	rest := s[a + start.len..]
	b := rest.index_(end)
	if b < 0 {
		return rest
	}
	return rest[..b]
}

// limit returns at most `max` bytes.
pub fn (s string) limit(max int) string {
	if s.len <= max {
		return s
	}
	return s[..max]
}

// compare returns -1, 0 or 1.
pub fn (s string) compare(b string) int {
	return int(C.__v_string_cmp(s, b))
}

pub fn compare_strings(a &string, b &string) int {
	return int(C.__v_string_cmp(*a, *b))
}

// Number parsing.

fn digit_value(c u8) int {
	if c >= `0` && c <= `9` {
		return int(c - `0`)
	}
	if c >= `a` && c <= `z` {
		return int(c - `a`) + 10
	}
	if c >= `A` && c <= `Z` {
		return int(c - `A`) + 10
	}
	return 99
}

// string_int_base is the base the number conversions of strings use:
// decimal, unless an explicit 0b, 0o or 0x prefix selects another one
// (0 then lets the parser read the prefix), as in V's library.
fn string_int_base(s string) int {
	start := if s.len > 0 && (s[0] == `+` || s[0] == `-`) { 1 } else { 0 }
	if s.len - start >= 2 && s[start] == `0` {
		c := s[start + 1]
		if c == `b` || c == `B` || c == `o` || c == `O` || c == `x` || c == `X` {
			return 0
		}
	}
	return 10
}

// parse_uint_lenient is V's strconv.common_parse_uint without errors: the
// value of the leading digits, saturated at the largest value of BIT_SIZE
// bits; misplaced underscores give 0.
fn parse_uint_lenient(s string, base_ int, bit_size int) u64 {
	if s.len == 0 {
		return 0
	}
	mut base := base_
	mut start := 0
	if base == 0 {
		base = 10
		if s[0] == `0` {
			base = 8
			if s.len >= 3 {
				ch := s[1] | 32
				if ch == `b` {
					base = 2
					start = 2
				} else if ch == `o` {
					start = 2
				} else if ch == `x` {
					base = 16
					start = 2
				}
				if start == 2 && s[start] == `_` {
					start++
				}
			}
		}
	}
	if start == s.len {
		return 0
	}
	max_val := if bit_size == 64 { max_u64 } else { (u64(1) << u64(bit_size)) - 1 }
	cutoff := max_u64 / u64(base) + 1
	mut n := u64(0)
	for i in start .. s.len {
		c := s[i]
		if c == `_` {
			if i == start || i >= s.len - 1 {
				return 0
			}
			if s[i - 1] == `_` || s[i + 1] == `_` {
				return 0
			}
			continue
		}
		mut sub := 0
		mut d := int(c) - 48
		if d >= 17 {
			sub++
			d -= 7
			if d >= 42 {
				sub++
				d -= 32
			}
		}
		if d < 0 || d > base - 1 || (sub == 0 && d > 9) {
			return n
		}
		if n >= cutoff {
			return max_val
		}
		n *= u64(base)
		if n > max_val || u64(d) > max_val - n {
			return max_val
		}
		n += u64(d)
	}
	return n
}

// parse_int_lenient is V's strconv.common_parse_int without errors.
fn parse_int_lenient(s0 string, base int, bit_size int) i64 {
	if s0.len == 0 {
		return 0
	}
	mut s := s0
	mut neg := false
	if s[0] == `+` {
		s = s[1..]
	} else if s[0] == `-` {
		neg = true
		s = s[1..]
	}
	un := parse_uint_lenient(s, base, bit_size)
	if un == 0 {
		return 0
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

pub fn (s string) int() int {
	return int(parse_int_lenient(s, string_int_base(s), int(sizeof(int)) * 8))
}

pub fn (s string) i64() i64 {
	return parse_int_lenient(s, string_int_base(s), 64)
}

pub fn (s string) i32() i32 {
	return i32(parse_int_lenient(s, string_int_base(s), 32))
}

pub fn (s string) i16() i16 {
	return i16(parse_int_lenient(s, string_int_base(s), 16))
}

pub fn (s string) i8() i8 {
	return i8(parse_int_lenient(s, string_int_base(s), 8))
}

pub fn (s string) u64() u64 {
	return parse_uint_lenient(s, string_int_base(s), 64)
}

pub fn (s string) u32() u32 {
	return u32(parse_uint_lenient(s, string_int_base(s), 32))
}

pub fn (s string) u16() u16 {
	return u16(parse_uint_lenient(s, string_int_base(s), 16))
}

pub fn (s string) u8() u8 {
	return u8(parse_uint_lenient(s, string_int_base(s), 8))
}

pub fn (s string) uint() uint {
	return uint(parse_uint_lenient(s, string_int_base(s), int(sizeof(uint)) * 8))
}

// The conversions to floating point numbers are left out with -Dnofloat,
// for programs that do not use floating point, such as kernels.
$if !nofloat ? {
	fn C.__v_parse_f64(s &u8, len int, ok &bool) f64

	// float_prefix_len is the length of the number at the start of S, as V's
	// strconv.atof64 reads it, or 0 if S does not start with one (a number
	// whose exponent has no digit is no number).
	fn float_prefix_len(s string) int {
		if s.len == 0 {
			return 0
		}
		mut i := 0
		if s[0] == `-` || s[0] == `+` {
			i++
		}
		mut has := false
		for i < s.len && ((s[i] >= `0` && s[i] <= `9`) || s[i] == `_`) {
			if s[i] != `_` {
				has = true
			}
			i++
		}
		if i < s.len && s[i] == `.` {
			i++
			for i < s.len && ((s[i] >= `0` && s[i] <= `9`) || s[i] == `_`) {
				if s[i] != `_` {
					has = true
				}
				i++
			}
		}
		if !has {
			return 0
		}
		if i < s.len && (s[i] == `e` || s[i] == `E`) {
			i++
			if i < s.len && (s[i] == `+` || s[i] == `-`) {
				i++
			}
			mut has_exp := false
			for i < s.len && ((s[i] >= `0` && s[i] <= `9`) || s[i] == `_`) {
				if s[i] != `_` {
					has_exp = true
				}
				i++
			}
			if !has_exp {
				return 0
			}
		}
		return i
	}

	pub fn (s string) f64() f64 {
		start := if s.len > 0 && (s[0] == `+` || s[0] == `-`) { 1 } else { 0 }
		if start < s.len && (s[start] | 32 == `i` || s[start] | 32 == `n`) {
			low := s.to_lower()
			mut ok := false
			if low == 'inf' || low == '+inf' || low == 'infinity' || low == '+infinity' {
				return C.__v_parse_f64('inf'.str, 3, &ok)
			}
			if low == '-inf' || low == '-infinity' {
				return -C.__v_parse_f64('inf'.str, 3, &ok)
			}
			if low == 'nan' {
				return C.__v_parse_f64('nan'.str, 3, &ok)
			}
			return 0
		}
		n := float_prefix_len(s)
		if n == 0 {
			return 0
		}
		mut ok := false
		return C.__v_parse_f64(s.str, n, &ok)
	}

	pub fn (s string) f32() f32 {
		return f32(s.f64())
	}
}

pub fn (s string) bool() bool {
	return s == 'true' || s == 't'
}

// is_int reports whether the string is a valid integer literal.
pub fn (s string) is_int() bool {
	mut i := 0
	if s.len > 0 && (s[0] == `-` || s[0] == `+`) {
		i++
	}
	if i >= s.len {
		return false
	}
	for i < s.len {
		if !(s[i] >= `0` && s[i] <= `9`) && s[i] != `_` {
			return false
		}
		i++
	}
	return true
}

// strip_margin removes the indentation up to `|` of every line.
pub fn (s string) strip_margin() string {
	lines := s.split('\n')
	mut res := []string{}
	for line in lines {
		t := line.trim_left(' \t')
		if t.starts_with('|') {
			res << t[1..]
		} else {
			res << line
		}
	}
	return res.join('\n')
}

// Bytes.

pub fn (c u8) ascii_str() string {
	return C.__v_string_from_bytes(&c, 1)
}

pub fn (c u8) is_digit() bool {
	return c >= `0` && c <= `9`
}

pub fn (c u8) is_hex_digit() bool {
	return (c >= `0` && c <= `9`) || (c >= `a` && c <= `f`) || (c >= `A` && c <= `F`)
}

pub fn (c u8) is_oct_digit() bool {
	return c >= `0` && c <= `7`
}

pub fn (c u8) is_bin_digit() bool {
	return c == `0` || c == `1`
}

pub fn (c u8) is_letter() bool {
	return (c >= `a` && c <= `z`) || (c >= `A` && c <= `Z`)
}

pub fn (c u8) is_alnum() bool {
	return c.is_letter() || c.is_digit()
}

pub fn (c u8) is_space() bool {
	return is_space(c)
}

pub fn (c u8) is_capital() bool {
	return c >= `A` && c <= `Z`
}

pub fn (c u8) is_lower() bool {
	return c >= `a` && c <= `z`
}

pub fn (c u8) to_upper() u8 {
	if c >= `a` && c <= `z` {
		return c - 32
	}
	return c
}

pub fn (c u8) to_lower() u8 {
	if c >= `A` && c <= `Z` {
		return c + 32
	}
	return c
}

pub fn (b []u8) hex() string {
	digits := '0123456789abcdef'
	mut out := []u8{len: b.len * 2}
	for i in 0 .. b.len {
		out[2 * i] = digits[b[i] >> 4]
		out[2 * i + 1] = digits[b[i] & 15]
	}
	return out.bytestr()
}

// Runes.

pub fn (r rune) bytes() []u8 {
	return r.str().bytes()
}

pub fn (r rune) length_in_bytes() int {
	if r < 0x80 {
		return 1
	}
	if r < 0x800 {
		return 2
	}
	if r < 0x10000 {
		return 3
	}
	return 4
}

// rune_case_lookup finds R in a sorted table of (code point, mapping)
// pairs.
fn rune_case_lookup(r rune, table []u32) rune {
	mut lo := 0
	mut hi := table.len / 2
	for lo < hi {
		mid := (lo + hi) / 2
		c := table[mid * 2]
		if c == u32(r) {
			return rune(table[mid * 2 + 1])
		}
		if c < u32(r) {
			lo = mid + 1
		} else {
			hi = mid
		}
	}
	return r
}

pub fn (r rune) to_upper() rune {
	if r < 0x80 {
		if r >= `a` && r <= `z` {
			return r - 32
		}
		return r
	}
	return rune_case_lookup(r, rune_upper_map[..])
}

pub fn (r rune) to_lower() rune {
	if r < 0x80 {
		if r >= `A` && r <= `Z` {
			return r + 32
		}
		return r
	}
	return rune_case_lookup(r, rune_lower_map[..])
}
