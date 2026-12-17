// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module strings

// split_after splits `s` after each `sep`, which ends every part but the
// last.  An empty `sep` gives `[s]`.
pub fn split_after(s string, sep string) []string {
	if sep == '' {
		return [s]
	}
	mut parts := []string{}
	mut from := 0
	for {
		i := s[from..].index(sep) or { break }
		parts << s[from..from + i + sep.len]
		from += i + sep.len
	}
	parts << s[from..]
	return parts
}

// lower_ascii returns `c` with an ASCII capital made small.
@[inline]
fn lower_ascii(c u8) u8 {
	return if c >= `A` && c <= `Z` { c + 32 } else { c }
}

// equal_fold returns whether `a` and `b` are equal but for the case of
// their ASCII letters.
pub fn equal_fold(a string, b string) bool {
	if a.len != b.len {
		return false
	}
	for i in 0 .. a.len {
		if lower_ascii(a[i]) != lower_ascii(b[i]) {
			return false
		}
	}
	return true
}

// last_index_any returns the index of the last byte of `s` that is one of
// the bytes of `chars`, or -1.
pub fn last_index_any(s string, chars string) int {
	if chars.len == 0 {
		return -1
	}
	mut set := [256]bool{}
	for c in chars {
		set[c] = true
	}
	for i := s.len - 1; i >= 0; i-- {
		if set[s[i]] {
			return i
		}
	}
	return -1
}

// contains_rune returns whether `s` holds the rune `r`.
pub fn contains_rune(s string, r rune) bool {
	for c in s.runes() {
		if c == r {
			return true
		}
	}
	return false
}

// indent returns `s` with `prefix` before each of its lines, but the first
// one when `skip_first` is true.
pub fn indent(s string, prefix string, skip_first bool) string {
	lines := s.split('\n')
	mut b := new_builder(s.len + lines.len * prefix.len)
	for i, line in lines {
		if i > 0 {
			b.write_u8(`\n`)
		}
		if i > 0 || !skip_first {
			b.write_string(prefix)
		}
		b.write_string(line)
	}
	return b.str()
}

// find_between_pair_rune returns what is between the first `start` of
// `input` and the `end` that balances it, or '' if there is none.
pub fn find_between_pair_rune(input string, start rune, end rune) string {
	runes := input.runes()
	mut depth := 0
	mut from := -1
	for i, r in runes {
		if r == start {
			if from < 0 {
				from = i + 1
			}
			depth++
		} else if from >= 0 && r == end {
			depth--
			if depth == 0 {
				return runes[from..i].string()
			}
		}
	}
	return ''
}

// runes_at returns whether `what` is in `runes` at `i`.
fn runes_at(runes []rune, i int, what []rune) bool {
	if i + what.len > runes.len {
		return false
	}
	for j, r in what {
		if runes[i + j] != r {
			return false
		}
	}
	return true
}

// find_between_pair_string returns what is between the first `start` of
// `input` and the `end` that balances it, or '' if there is none or a
// marker is empty.
pub fn find_between_pair_string(input string, start string, end string) string {
	if start == '' || end == '' {
		return ''
	}
	runes := input.runes()
	sr := start.runes()
	er := end.runes()
	mut depth := 0
	mut from := -1
	mut i := 0
	for i < runes.len {
		if runes_at(runes, i, sr) {
			i += sr.len
			if from < 0 {
				from = i
			}
			depth++
			continue
		}
		if from >= 0 && runes_at(runes, i, er) {
			depth--
			if depth == 0 {
				return runes[from..i].string()
			}
			i += er.len
			continue
		}
		i++
	}
	return ''
}
