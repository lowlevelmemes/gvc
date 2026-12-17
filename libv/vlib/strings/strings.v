// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module strings

// repeat returns a string of `n` copies of the byte `c`.
pub fn repeat(c u8, n int) string {
	if n <= 0 {
		return ''
	}
	mut b := new_builder(n)
	for _ in 0 .. n {
		b.write_u8(c)
	}
	return b.str()
}

// repeat_string returns a string of `n` copies of `s`.
pub fn repeat_string(s string, n int) string {
	return s.repeat(n)
}

// levenshtein_distance returns the Levenshtein distance between `a` and `b`.
pub fn levenshtein_distance(a string, b string) int {
	if a.len == 0 {
		return b.len
	}
	if b.len == 0 {
		return a.len
	}
	mut f := []int{len: b.len + 1, init: index}
	for ca in a {
		mut j := 1
		mut fj1 := f[0]
		f[0]++
		for cb in b {
			mut mn := if f[j] + 1 <= f[j - 1] + 1 { f[j] + 1 } else { f[j - 1] + 1 }
			if cb != ca {
				mn = if mn <= fj1 + 1 { mn } else { fj1 + 1 }
			} else {
				mn = if mn <= fj1 { mn } else { fj1 }
			}
			fj1 = f[j]
			f[j] = mn
			j++
		}
	}
	return f[f.len - 1]
}

// split_capital splits `s` before each capital letter.
pub fn split_capital(s string) []string {
	mut res := []string{}
	mut word_start := 0
	for idx, c in s {
		if c >= `A` && c <= `Z` {
			if word_start != idx {
				res << s[word_start..idx]
			}
			word_start = idx
		}
	}
	if word_start != s.len {
		res << s[word_start..]
	}
	return res
}

// find_between_pair_u8 returns the text between the first `start` byte and
// its matching `end` byte.
pub fn find_between_pair_u8(input string, start u8, end u8) string {
	mut marks := 0
	mut start_index := -1
	for i, b in input {
		if b == start {
			if start_index == -1 {
				start_index = i + 1
			}
			marks++
			continue
		}
		if start_index > 0 {
			if b == end {
				marks--
				if marks == 0 {
					return input[start_index..i]
				}
			}
		}
	}
	return ''
}

// wrap breaks `s` into lines of at most `width` bytes, at spaces.
pub fn wrap(s string, width int) string {
	words := s.fields()
	if words.len == 0 {
		return ''
	}
	mut sb := new_builder(s.len)
	mut line_len := 0
	for i, w in words {
		if i > 0 {
			if line_len + 1 + w.len > width {
				sb.write_u8(`\n`)
				line_len = 0
			} else {
				sb.write_u8(` `)
				line_len++
			}
		}
		sb.write_string(w)
		line_len += w.len
	}
	return sb.str()
}
