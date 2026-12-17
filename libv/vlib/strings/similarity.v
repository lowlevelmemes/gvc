// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module strings

// hamming_distance returns the number of positions at which the bytes of `a`
// and `b` differ, counting those that only the longer has.
pub fn hamming_distance(a string, b string) int {
	common := if a.len < b.len { a.len } else { b.len }
	mut d := if a.len < b.len { b.len - a.len } else { a.len - b.len }
	for i in 0 .. common {
		if a[i] != b[i] {
			d++
		}
	}
	return d
}

// levenshtein_pairs returns the Levenshtein distances of the bytes of all the
// pairs of `words`, in the order (0, 1), (0, 2), ..., (1, 2), ...  It fails for
// more than 65536 words, or 32768 where int has 32 bits.
pub fn levenshtein_pairs(words []string) ![]int {
	if words.len > 65536 {
		return error('too many words for a pairwise distance array')
	}
	if max_int == max_i32 && words.len > 32768 {
		return error('pairwise distance array too large for 32-bit targets')
	}
	if words.len < 2 {
		return []int{}
	}
	mut out := []int{cap: int(i64(words.len) * (words.len - 1) / 2)}
	for i in 0 .. words.len {
		for j in i + 1 .. words.len {
			out << levenshtein_distance(words[i], words[j])
		}
	}
	return out
}

// The similarities are left out with -Dnofloat, for programs that do not use
// floating point, such as kernels.
$if !nofloat ? {
	// bigram returns the pair of bytes of `s` at `i` as one number.
	@[inline]
	fn bigram(s string, i int) u16 {
		return (u16(s[i]) << 8) | u16(s[i + 1])
	}

	// levenshtein_distance_percentage returns how similar `a` and `b` are,
	// from 0 to 100, by their Levenshtein distance and the length of the
	// longer.  Two empty strings are 100 percent similar.
	pub fn levenshtein_distance_percentage(a string, b string) f32 {
		longest := if a.len >= b.len { a.len } else { b.len }
		if longest == 0 {
			return 100.0
		}
		return (1.00 - f32(levenshtein_distance(a, b)) / f32(longest)) * 100.00
	}

	// dice_coefficient returns the Sørensen–Dice coefficient of the byte
	// pairs of `s1` and `s2`: from 0.0, nothing alike, to 1.0, the same.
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
		short := if s1.len <= s2.len { s1 } else { s2 }
		long := if s1.len <= s2.len { s2 } else { s1 }
		mut counts := map[u16]int{}
		for i in 0 .. short.len - 1 {
			counts[bigram(short, i)]++
		}
		mut common := 0
		for i in 0 .. long.len - 1 {
			g := bigram(long, i)
			if counts[g] > 0 {
				counts[g]--
				common++
			}
		}
		return 2.0 * f32(common) / (f32(short.len) + f32(long.len) - 2)
	}

	// hamming_similarity returns how similar `a` and `b` are by their
	// Hamming distance: from 0.0, nothing alike, to 1.0, the same.
	pub fn hamming_similarity(a string, b string) f32 {
		longest := if a.len >= b.len { a.len } else { b.len }
		if longest == 0 {
			return 1.0
		}
		return 1.00 - f32(hamming_distance(a, b)) / f32(longest)
	}

	// jaro_similarity returns the Jaro similarity of the bytes of `a` and
	// `b`: from 0.0, nothing alike, to 1.0, the same.
	pub fn jaro_similarity(a string, b string) f64 {
		if a.len == 0 && b.len == 0 {
			return 1.0
		}
		if a.len == 0 || b.len == 0 {
			return 0.0
		}
		longest := if a.len >= b.len { a.len } else { b.len }
		window := if longest / 2 - 1 > 0 { longest / 2 - 1 } else { 0 }
		mut a_hit := []bool{len: a.len}
		mut b_hit := []bool{len: b.len}
		mut matches := 0
		for i in 0 .. a.len {
			lo := if i - window > 0 { i - window } else { 0 }
			hi := if i + window + 1 < b.len { i + window + 1 } else { b.len }
			for k in lo .. hi {
				if !b_hit[k] && a[i] == b[k] {
					a_hit[i] = true
					b_hit[k] = true
					matches++
					break
				}
			}
		}
		if matches == 0 {
			return 0.0
		}
		mut half_transpositions := 0
		mut k := 0
		for i in 0 .. a.len {
			if !a_hit[i] {
				continue
			}
			for !b_hit[k] {
				k++
			}
			if a[i] != b[k] {
				half_transpositions++
			}
			k++
		}
		m := f64(matches)
		t := f64(half_transpositions) / 2
		return (m / f64(a.len) + m / f64(b.len) + (m - t) / m) / 3
	}

	// jaro_winkler_similarity returns the Jaro-Winkler similarity of the
	// bytes of `a` and `b`, which weighs a common prefix of up to 4 bytes
	// with a factor of 0.1: from 0.0, nothing alike, to 1.0, the same.
	pub fn jaro_winkler_similarity(a string, b string) f64 {
		mut prefix := 0
		for prefix < 4 && prefix < a.len && prefix < b.len && a[prefix] == b[prefix] {
			prefix++
		}
		j := jaro_similarity(a, b)
		return j + f64(prefix) * 0.1 * (1 - j)
	}

	// get_close_matches returns the `candidates` that are at least `cutoff`
	// percent similar to `word` by levenshtein_distance_percentage, the
	// most similar first, those equally similar in their order in
	// `candidates`. It panics if `cutoff` is not a number from 0 to 100.
	pub fn get_close_matches(word string, candidates []string, cutoff f32) []string {
		if !(cutoff >= 0 && cutoff <= 100) {
			panic('strings.get_close_matches: cutoff must be in 0..100, got ${cutoff}')
		}
		mut names := []string{}
		mut scores := []f32{}
		for c in candidates {
			score := levenshtein_distance_percentage(word, c)
			if score < cutoff {
				continue
			}
			// Insertion keeps equal scores in their order.
			mut at := names.len
			for at > 0 && scores[at - 1] < score {
				at--
			}
			names.insert(at, c)
			scores.insert(at, score)
		}
		return names
	}
}
