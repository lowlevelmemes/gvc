// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module strings

// cut returns what comes before and after the first `sep` in `s`, and
// true, or `s`, '' and false when `s` holds no `sep`.  An empty `sep` is
// found at the start.
pub fn cut(s string, sep string) (string, string, bool) {
	if sep == '' {
		return '', s, true
	}
	i := s.index(sep) or { return s, '', false }
	return s[..i], s[i + sep.len..], true
}

// cut_last returns what comes before and after the last `sep` in `s`,
// and true, or `s`, '' and false when `s` holds no `sep`.  An empty `sep`
// is found at the end.
pub fn cut_last(s string, sep string) (string, string, bool) {
	if sep == '' {
		return s, '', true
	}
	i := s.last_index(sep) or { return s, '', false }
	return s[..i], s[i + sep.len..], true
}

// cut_prefix returns `s` without `prefix`, and whether it started with it.
pub fn cut_prefix(s string, prefix string) (string, bool) {
	if !s.starts_with(prefix) {
		return s, false
	}
	return s[prefix.len..], true
}

// cut_suffix returns `s` without `suffix`, and whether it ended with it.
pub fn cut_suffix(s string, suffix string) (string, bool) {
	if !s.ends_with(suffix) {
		return s, false
	}
	return s[..s.len - suffix.len], true
}
