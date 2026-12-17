// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module strings

// fill returns `need` runes of `pad`, repeated from its start.
fn fill(pad []rune, need int) string {
	mut out := []rune{cap: need}
	for out.len < need {
		out << pad[out.len % pad.len]
	}
	return out.string()
}

// pad_left returns `s` padded on the left with `pad`, repeated and cut on
// the right as needed, to at least `width` runes.  An empty `pad`, or a
// `s` of `width` runes or more, gives `s` as it is.
pub fn pad_left(s string, width int, pad string) string {
	n := s.runes().len
	if pad == '' || n >= width {
		return s
	}
	return fill(pad.runes(), width - n) + s
}

// pad_right returns `s` padded on the right with `pad`, repeated and cut
// on the right as needed, to at least `width` runes.  An empty `pad`, or
// a `s` of `width` runes or more, gives `s` as it is.
pub fn pad_right(s string, width int, pad string) string {
	n := s.runes().len
	if pad == '' || n >= width {
		return s
	}
	return s + fill(pad.runes(), width - n)
}

// center returns `s` in the middle of `width` runes or more, padded with
// `pad` on both sides, each side from the start of `pad`; the right side
// gets the rune that cannot be split evenly.  An empty `pad`, or a `s` of
// `width` runes or more, gives `s` as it is.
pub fn center(s string, width int, pad string) string {
	n := s.runes().len
	if pad == '' || n >= width {
		return s
	}
	p := pad.runes()
	left := (width - n) / 2
	return fill(p, left) + s + fill(p, width - n - left)
}

// zfill returns `s` padded on the left with zeros to at least `width`
// runes, after a leading `+` or `-`.
pub fn zfill(s string, width int) string {
	n := s.runes().len
	if n >= width {
		return s
	}
	zeros := repeat(`0`, width - n)
	if s.len > 0 && (s[0] == `+` || s[0] == `-`) {
		return s[..1] + zeros + s[1..]
	}
	return zeros + s
}
