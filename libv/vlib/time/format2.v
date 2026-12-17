// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module time

// ordinal returns `n` followed by its English ordinal suffix.
fn ordinal(n int) string {
	if n > 3 && n < 21 {
		return '${n}th'
	}
	return match n % 10 {
		1 { '${n}st' }
		2 { '${n}nd' }
		3 { '${n}rd' }
		else { '${n}th' }
	}
}

// The tokens of custom_format of 2, 3 and 4 letters; the others have 1.
const format_tokens_2 = ['MM', 'Mo', 'DD', 'Do', 'YY', 'ss', 'kk', 'NN', 'mm', 'hh', 'HH',
	'ii', 'ZZ', 'dd', 'Qo', 'QQ', 'wo', 'ww']
const format_tokens_3 = ['MMM', 'DDD', 'ZZZ', 'ddd']
const format_tokens_4 = ['MMMM', 'DDDD', 'DDDo', 'dddd', 'YYYY']

// zone_offset_str returns the offset from UTC of the zone of `t`, or of
// local time, as the token Z (+1), ZZ (+0100) or ZZZ (+01:00) of
// custom_format has it.
fn (t Time) zone_offset_str(token string) string {
	off := if t.has_location() { (t.zone() or { Zone{} }).offset } else { offset() }
	sign := if off < 0 { '-' } else { '+' }
	a := if off < 0 { -off } else { off }
	hours := a / seconds_per_hour
	minutes := (a % seconds_per_hour) / seconds_per_minute
	return match token {
		'Z' { '${sign}${hours}' }
		'ZZ' { '${sign}${hours:02}${minutes:02}' }
		else { '${sign}${hours:02}:${minutes:02}' }
	}
}

// custom_format returns `t` in the format `s`, whose tokens are those of
// the official module, such as YYYY, MM, DD, HH, mm, ss, MMMM, Do, dddd,
// A and ZZZ; other characters are written as they are.
pub fn (t Time) custom_format(s string) string {
	mut tokens := []string{}
	mut i := 0
	for i < s.len {
		mut n := 1
		for j := 4; j > 1; j-- {
			if i + j <= s.len {
				w := s[i..i + j]
				if (j == 2 && w in format_tokens_2) || (j == 3 && w in format_tokens_3)
					|| (j == 4 && w in format_tokens_4) {
					n = j
					break
				}
			}
		}
		tokens << s[i..i + n]
		i += n
	}
	month := if t.month < 1 { 0 } else if t.month > 12 { 11 } else { t.month - 1 }
	dow := t.day_of_week()
	day := if dow < 1 { 0 } else if dow > 7 { 6 } else { dow - 1 }
	h12 := (t.hour + 11) % 12 + 1
	hi := if t.hour > 12 { t.hour - 12 } else { t.hour }
	hk := if t.hour == 0 { 24 } else { t.hour }
	quarter := (t.month - 1) / 3 + 1
	mut b := []u8{cap: s.len * 2}
	for tok in tokens {
		piece := match tok {
			'M' { t.month.str() }
			'MM' { '${t.month:02}' }
			'Mo' { ordinal(t.month) }
			'MMM' { long_months[month][..3] }
			'MMMM' { long_months[month] }
			'D' { t.day.str() }
			'DD' { '${t.day:02}' }
			'Do' { ordinal(t.day) }
			'DDD' { t.year_day().str() }
			'DDDD' { '${t.year_day():03}' }
			'DDDo' { ordinal(t.year_day()) }
			'd' { '${dow % 7}' }
			'dd' { long_days[day][..2] }
			'ddd' { long_days[day][..3] }
			'dddd' { long_days[day] }
			'c' { dow.str() }
			'YY' { if t.year < 0 { t.year.str()#[2..4] } else { '${t.year % 100:02}' } }
			'YYYY' { if t.year < 0 { t.year.str() } else { '${t.year:04}' } }
			'H' { t.hour.str() }
			'HH' { '${t.hour:02}' }
			'h' { h12.str() }
			'hh' { '${h12:02}' }
			'i' { hi.str() }
			'ii' { '${hi:02}' }
			'k' { hk.str() }
			'kk' { '${hk:02}' }
			'm' { t.minute.str() }
			'mm' { '${t.minute:02}' }
			's' { t.second.str() }
			'ss' { '${t.second:02}' }
			'w' { t.week_of_year().str() }
			'ww' { '${t.week_of_year():02}' }
			'wo' { ordinal(t.week_of_year()) }
			'Q' { quarter.str() }
			'QQ' { '${quarter:02}' }
			'Qo' { ordinal(quarter) }
			'N' { 'AD' }
			'NN' { 'Anno Domini' }
			'Z', 'ZZ', 'ZZZ' { t.zone_offset_str(tok) }
			'a' { if t.hour < 12 { 'am' } else { 'pm' } }
			'A' { if t.hour < 12 { 'AM' } else { 'PM' } }
			else { tok }
		}
		b << piece.bytes()
	}
	return b.bytestr()
}

// The bound of the magnitude of a parsed duration: that of min_i64.
const duration_limit = u64(1) << 63

fn invalid_duration(s string) IError {
	return error('invalid duration: "${s}"')
}

// parse_duration parses a duration such as '300ms', '-1.5h' or '2h45m30.5s':
// an optional sign, then numbers with an optional fraction, each followed
// by a unit: ns, us (or µs), ms, s, m or h.  0, +0 and -0 need no unit.
pub fn parse_duration(s string) !Duration {
	mut pos := 0
	neg := s.len > 0 && s[0] == `-`
	if s.len > 0 && (s[0] == `-` || s[0] == `+`) {
		pos = 1
	}
	if s.len == pos + 1 && s[pos] == `0` {
		return Duration(0)
	}
	if pos == s.len {
		return invalid_duration(s)
	}
	mut total := u64(0)
	for pos < s.len {
		if s[pos] != `.` && !s[pos].is_digit() {
			return invalid_duration(s)
		}
		mut whole := u64(0)
		start := pos
		for pos < s.len && s[pos].is_digit() {
			if whole > duration_limit / 10 {
				return invalid_duration(s)
			}
			whole = whole * 10 + u64(s[pos] - `0`)
			if whole > duration_limit {
				return invalid_duration(s)
			}
			pos++
		}
		mut ndigits := pos - start
		mut frac := u64(0)
		mut scale := 1.0
		if pos < s.len && s[pos] == `.` {
			pos++
			fstart := pos
			mut full := false
			for pos < s.len && s[pos].is_digit() {
				// The digits below the precision of a Duration are left out.
				if !full {
					next := frac * 10 + u64(s[pos] - `0`)
					if frac > (duration_limit - 1) / 10 || next > duration_limit {
						full = true
					} else {
						frac = next
						scale *= 10
					}
				}
				pos++
			}
			ndigits += pos - fstart
		}
		if ndigits == 0 {
			return invalid_duration(s)
		}
		ustart := pos
		for pos < s.len && s[pos] != `.` && !s[pos].is_digit() {
			pos++
		}
		if pos == ustart {
			return error('missing unit in duration: "${s}"')
		}
		name := s[ustart..pos]
		unit := match name {
			'ns' { u64(nanosecond) }
			'us', '\u00b5s', '\u03bcs' { u64(microsecond) }
			'ms' { u64(millisecond) }
			's' { u64(second) }
			'm' { u64(minute) }
			'h' { u64(hour) }
			else { return error('unknown unit "${name}" in duration: "${s}"') }
		}
		if whole > duration_limit / unit {
			return invalid_duration(s)
		}
		mut value := whole * unit
		if frac > 0 {
			value += u64(f64(frac) * (f64(unit) / scale))
			if value > duration_limit {
				return invalid_duration(s)
			}
		}
		if value > duration_limit - total {
			return invalid_duration(s)
		}
		total += value
	}
	if neg {
		return if total == duration_limit { Duration(min_i64) } else { Duration(-i64(total)) }
	}
	if total > u64(max_i64) {
		return invalid_duration(s)
	}
	return Duration(i64(total))
}
