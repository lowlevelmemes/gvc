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

// The similarity percentages are left out with -Dnofloat, for programs that
// do not use floating point, such as kernels.
$if !nofloat ? {
	// levenshtein_distance_percentage returns how similar `a` and `b` are, from
	// 0.0 to 100.0, after their Levenshtein distance.
	pub fn levenshtein_distance_percentage(a string, b string) f32 {
		d := levenshtein_distance(a, b)
		l := if a.len >= b.len { a.len } else { b.len }
		if l == 0 {
			return f32(100.0)
		}
		return (1.0 - f32(d) / f32(l)) * 100.0
	}

	// dice_coefficient returns the similarity of `s1` and `s2` after their
	// bigrams, from 0.0 to 1.0.
	pub fn dice_coefficient(s1 string, s2 string) f32 {
		if s1.len == 0 || s2.len == 0 {
			return 0.0
		}
		if s1 == s2 {
			return 1.0
		}
		if s1.len < 2 || s2.len < 2 {
			return 0.0
		}
		a := if s1.len > s2.len { s1 } else { s2 }
		b := if a == s1 { s2 } else { s1 }
		mut first_bigrams := map[string]int{}
		for i in 0 .. a.len - 1 {
			bigram := a[i..i + 2]
			q := if bigram in first_bigrams { first_bigrams[bigram] + 1 } else { 1 }
			first_bigrams[bigram] = q
		}
		mut intersection_size := 0
		for i in 0 .. b.len - 1 {
			bigram := b[i..i + 2]
			count := if bigram in first_bigrams { first_bigrams[bigram] } else { 0 }
			if count > 0 {
				first_bigrams[bigram] = count - 1
				intersection_size++
			}
		}
		return (2.0 * f32(intersection_size)) / (f32(a.len) + f32(b.len) - 2)
	}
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
