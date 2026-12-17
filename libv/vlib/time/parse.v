// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module time

import strconv

// The parsing of dates and times, as the official time module does it,
// with its errors.

// TimeParseError is the error of a date and time that could not be read.
pub struct TimeParseError {
	Error
	code    int
	message string
}

// msg returns the message of the error.
pub fn (err TimeParseError) msg() string {
	return 'Invalid time format code: ${err.code}, error: ${err.message}'
}

fn error_invalid_time(code int, message string) IError {
	return TimeParseError{
		code:    code
		message: message
	}
}

fn validate_time_bounds(hour int, minute int, second int, nanosecond int) ! {
	if hour < 0 || hour > 23 {
		return error('invalid hour: ${hour}')
	}
	if minute < 0 || minute > 59 {
		return error('invalid minute: ${minute}')
	}
	if second < 0 || second > 59 {
		return error('invalid second: ${second}')
	}
	if nanosecond < 0 || nanosecond > 1_000_000_000 {
		return error('invalid nanosecond: ${nanosecond}')
	}
}

fn validate_timezone_offset(hours int, minutes int) ! {
	if hours < 0 || hours > 23 {
		return error_invalid_time(16, 'offset hour must be between 0 and 23')
	}
	if minutes < 0 || minutes > 59 {
		return error_invalid_time(17, 'offset minute must be between 0 and 59')
	}
}

// extract_hms reads HH:MM:SS at the start of `s`, with an optional
// fraction of second and an optional Z after it.
fn extract_hms(s string) !(int, int, int, int) {
	mut v := [0, 0, 0]
	for i in 0 .. 8 {
		if i == 2 || i == 5 {
			if s[i] != `:` {
				return error('time separator error: expected `:`, not `${[s[i]].bytestr()}` in position ${i}')
			}
			continue
		}
		if s[i] < `0` || s[i] > `9` {
			return error('`HH:MM:SS` match error: expected digit, not `${s[i]}` in position ${i}')
		}
		v[i / 3] = v[i / 3] * 10 + int(s[i] - `0`)
	}
	mut ns := 0
	if s.len == 9 {
		if s[8] != `Z` && s[8] != `z` {
			return error('timezone error: expected "Z" or "z" at the end of the string')
		}
		validate_time_bounds(v[0], v[1], v[2], ns)!
		return v[0], v[1], v[2], ns
	}
	if s.len < 9 {
		return error('datetime string is too short')
	}
	if s[8] == `.` {
		mut n := 0
		for i := 9; i < s.len; i++ {
			c := s[i]
			if c < `0` || c > `9` {
				if c == `Z` || c == `z` {
					if i != s.len - 1 {
						return error('timezone error: "Z" or "z" can only be at the end of the string')
					}
					break
				}
				if c == `+` || c == `-` {
					break
				}
				return error('nanoseconds error: expected digit, not `${c}` in position ${i}')
			}
			if i < 18 {
				ns = ns * 10 + int(c - `0`)
				n++
			}
		}
		for n < 9 {
			ns *= 10
			n++
		}
	}
	validate_time_bounds(v[0], v[1], v[2], ns)!
	return v[0], v[1], v[2], ns
}

// extract_ymd reads YYYY-MM-DD at the start of `s`.
fn extract_ymd(s string) !(int, int, int) {
	mut v := [0, 0, 0]
	for i in 0 .. 10 {
		if i == 4 || i == 7 {
			if s[i] != `-` {
				return error('date separator error:expected "${u8(`-`)}", not `${s[i]}` in position ${i}')
			}
			continue
		}
		if s[i] < `0` || s[i] > `9` {
			return error('`YYYY-MM-DD` match error: expected digit, not `${s[i]}` in position ${i}')
		}
		k := if i < 4 { 0 } else if i < 7 { 1 } else { 2 }
		v[k] = v[k] * 10 + int(s[i] - `0`)
	}
	if v[1] < 1 || v[1] > 12 {
		return error('date error: invalid month ${v[1]}')
	}
	if v[2] < 1 || v[2] > 31 {
		return error('date error: invalid day ${v[2]}')
	}
	return v[0], v[1], v[2]
}

fn is_rfc3339_offset(s string) bool {
	if s.len == 1 {
		return s[0] == `Z` || s[0] == `z`
	}
	return s.len == 6 && (s[0] == `+` || s[0] == `-`) && s[1].is_digit() && s[2].is_digit()
		&& s[3] == `:` && s[4].is_digit() && s[5].is_digit()
}

// parse_rfc3339 parses an RFC 3339 date and time, such as
// 2024-07-15T18:30:45.123-05:00: a time with an offset other than 0 keeps
// its calendar fields, in a location of that offset.
pub fn parse_rfc3339(s string) !Time {
	if s == '' {
		return error_invalid_time(0, 'datetime string is empty')
	}
	if s.len < 8 {
		return error('string is too short to parse')
	}
	if s[2] == `:` && s[5] == `:` {
		return error('missing date part of RFC 3339')
	}
	if !(s.len >= 10 && s[4] == `-` && s[7] == `-`) {
		return error('invalid date part of RFC 3339: expected YYYY-MM-DD')
	}
	year, month, day := extract_ymd(s)!
	if s.len <= 10 {
		return error('date-time too short to parse')
	}
	if s[10] != `T` && s[10] != `t` && s[10] != ` ` {
		return error('invalid date-time separator:${s[10].ascii_str()}')
	}
	mut hour := 0
	mut minute := 0
	mut sec := 0
	mut ns := 0
	if s.len >= 20 {
		hour, minute, sec, ns = extract_hms(s[11..])!
		mut tz := 19
		if s[tz] == `.` {
			tz++
			for s[tz] != `Z` && s[tz] != `z` && s[tz] != `+` && s[tz] != `-` {
				tz++
				if tz == s.len {
					return error('timezone error: expected "Z" or "z" or "+" or "-" in position ${tz}, not "${[
						s[s.len - 1],
					].bytestr()}"')
				}
			}
			if tz == 20 {
				return error('nanoseconds error: expected at least one digit after "."')
			}
		}
		if !is_rfc3339_offset(s[tz..]) {
			return error('timezone error: expected "Z", "z", "+hh:mm" or "-hh:mm", not "${s[tz..]}"')
		}
	}
	if 19 >= s.len {
		return error('timezone error: datetime string is too short')
	}
	c := s[19]
	if c != `Z` && c != `z` && c != `+` && c != `-` && c != `.` {
		return error('timezone error: expected "Z" or "z" or "+" or "-" in position 19, not "${[
			c,
		].bytestr()}"')
	}
	wall := Time{
		year:       year
		month:      month
		day:        day
		hour:       hour
		minute:     minute
		second:     sec
		nanosecond: ns
	}
	last := s[s.len - 1]
	if last == `Z` || last == `z` {
		return new_checked(wall)
	}
	if s.len < 25 {
		return error('datetime string is too short')
	}
	if s[s.len - 3] != `:` {
		return error('timezone separator error: expected ":", not `${[s[21]].bytestr()}` in position 21')
	}
	if s[s.len - 5..] == '00:00' {
		return new_checked(wall)
	}
	oh := int(s[s.len - 5] - `0`) * 10 + int(s[s.len - 4] - `0`)
	om := int(s[s.len - 2] - `0`) * 10 + int(s[s.len - 1] - `0`)
	validate_timezone_offset(oh, om)!
	mut off := oh * 60 + om
	if s[s.len - 6] == `-` {
		off = -off
	}
	return fixed_offset_time(new_checked(wall)!, off * seconds_per_minute)
}

// parse parses a UTC date and time in the format YYYY-MM-DD HH:mm:ss.
pub fn parse(s string) !Time {
	if s == '' {
		return error_invalid_time(0, 'datetime string is empty')
	}
	pos := s.index(' ') or { return error_invalid_time(1, 'string has no space between date and time') }
	ymd := s[..pos].split('-')
	if ymd.len != 3 {
		return error_invalid_time(2, 'date must be in the form of y-m-d')
	}
	hms := s[pos..].split(':')
	if hms.len != 3 {
		return error_invalid_time(9, 'time must be in the form of H:i:s')
	}
	hour_ := hms[0][1..]
	year := strconv.atoi(ymd[0]) or { return error_invalid_time(0, 'invalid year format: ${ymd[0]}') }
	month := strconv.atoi(ymd[1]) or {
		return error_invalid_time(0, 'invalid month format: ${ymd[1]}')
	}
	day := strconv.atoi(ymd[2]) or { return error_invalid_time(0, 'invalid day format: ${ymd[2]}') }
	hour := strconv.atoi(hour_) or { return error_invalid_time(0, 'invalid hour format: ${hour_}') }
	minute := strconv.atoi(hms[1]) or {
		return error_invalid_time(0, 'invalid minute format: ${hms[1]}')
	}
	sec := strconv.atoi(hms[2]) or {
		return error_invalid_time(0, 'invalid second format: ${hms[2]}')
	}
	if year > 9999 || year < -9999 {
		return error_invalid_time(3, 'year must be between -10000 and 10000')
	}
	if month > 12 || month < 1 {
		return error_invalid_time(4, 'month must be between 1 and 12')
	}
	if day > 31 || day < 1 {
		return error_invalid_time(5, 'day must be between 1 and 31')
	}
	if hour > 23 || hour < 0 {
		return error_invalid_time(6, 'hours must be between 0 and 24')
	}
	if minute > 59 || minute < 0 {
		return error_invalid_time(7, 'minutes must be between 0 and 60')
	}
	if sec > 59 || sec < 0 {
		return error_invalid_time(8, 'seconds must be between 0 and 60')
	}
	return new_checked(Time{
		year:   year
		month:  month
		day:    day
		hour:   hour
		minute: minute
		second: sec
	})
}

fn is_c_space(c u8) bool {
	return c == ` ` || (c >= `\t` && c <= `\r`)
}

// scan reads `s` as C's sscanf does with the format `fmt`, whose
// directives are %Nd and %c, into `vals`, which keep the values of the
// directives that did not convert.  It returns the number of conversions,
// or -1 if the input ended before the first one.
fn scan(s string, fmt string, mut vals []int) int {
	mut si := 0
	mut fi := 0
	mut di := 0
	mut count := 0
	for fi < fmt.len {
		f := fmt[fi]
		if f == `%` {
			fi++
			mut width := 0
			for fmt[fi] >= `0` && fmt[fi] <= `9` {
				width = width * 10 + int(fmt[fi] - `0`)
				fi++
			}
			conv := fmt[fi]
			fi++
			if conv == `c` {
				if si >= s.len {
					return if count == 0 { -1 } else { count }
				}
				vals[di] = int(s[si])
				si++
				di++
				count++
				continue
			}
			for si < s.len && is_c_space(s[si]) {
				si++
			}
			if si >= s.len {
				return if count == 0 { -1 } else { count }
			}
			mut used := 0
			mut neg := false
			if s[si] == `+` || s[si] == `-` {
				neg = s[si] == `-`
				si++
				used++
			}
			mut n := 0
			mut digits := 0
			for si < s.len && used < width && s[si] >= `0` && s[si] <= `9` {
				n = n * 10 + int(s[si] - `0`)
				si++
				used++
				digits++
			}
			if digits == 0 {
				return count
			}
			vals[di] = if neg { -n } else { n }
			di++
			count++
		} else if is_c_space(f) {
			for si < s.len && is_c_space(s[si]) {
				si++
			}
			fi++
		} else {
			if si >= s.len {
				return if count == 0 { -1 } else { count }
			}
			if s[si] != f {
				return count
			}
			si++
			fi++
		}
	}
	return count
}

fn parse_iso8601_date(s string) !(int, int, int) {
	mut v := [0, 0, 0, 0]
	count := scan(s, '%4d-%2d-%2d%c', mut v)
	if count != 3 {
		return error_invalid_time(10, 'datetime string must have 3 components, but has ${count}')
	}
	if v[0] > 9999 {
		return error_invalid_time(13, 'year must be smaller than 10000')
	}
	if v[1] < 1 || v[1] > 12 {
		return error_invalid_time(14, 'month must be between 1 and 12')
	}
	if v[2] < 1 || v[2] > 31 {
		return error_invalid_time(15, 'day must be between 1 and 31')
	}
	return v[0], v[1], v[2]
}

// iso8601_fraction scales `fraction`, the digits of the fraction of
// second of `s` that were read, to nanoseconds.
fn iso8601_fraction(s string, fraction int) int {
	mut ns := fraction
	mut n := 0
	if dot := s.index('.') {
		for i := dot + 1; i < s.len && s[i].is_digit(); i++ {
			n++
		}
	}
	for n < 9 {
		ns *= 10
		n++
	}
	return ns
}

fn parse_iso8601_time(s string) !(int, int, int, int, i64, bool) {
	// hour, minute, second, fraction, zone, offset hour and minute.
	mut v := [0, 0, 0, 0, int(`a`), 0, 0]
	mut ns := 0
	mut w := [v[0], v[1], v[2], v[3], v[4]]
	mut count := scan(s, '%2d:%2d:%2d.%9d%c', mut w)
	v[0], v[1], v[2], v[4] = w[0], w[1], w[2], w[4]
	ns = w[3]
	if count == 5 && v[4] == int(`Z`) {
		ns = iso8601_fraction(s, ns)
	} else {
		count = scan(s, '%2d:%2d:%2d.%9d%c%2d:%2d', mut v)
		if count < 4 {
			mut x := [v[0], v[1], v[2], v[4], v[5], v[6]]
			count = scan(s, '%2d:%2d:%2d%c%2d:%2d', mut x)
			v[0], v[1], v[2], v[4], v[5], v[6] = x[0], x[1], x[2], x[3], x[4], x[5]
			count++
		}
		if count < 4 {
			return error_invalid_time(10, 'malformed date')
		}
		ns = iso8601_fraction(s, v[3])
	}
	zone := v[4]
	is_local := zone == int(`a`) && count == 4
	is_utc := zone == int(`Z`) && count == 5
	if !(count == 7 || is_local || is_utc) {
		return error_invalid_time(11, 'malformed date')
	}
	if zone != int(`+`) && zone != int(`-`) && !is_utc && !is_local {
		return error_invalid_time(12, 'missing timezone')
	}
	validate_timezone_offset(v[5], v[6])!
	mut off := i64(0)
	if v[5] > 0 {
		off += 3600 * v[5]
	}
	if v[6] > 0 {
		off += 60 * v[6]
	}
	if zone == int(`+`) {
		off = -off
	}
	return v[0], v[1], v[2], ns, off, is_local
}

// parse_iso8601 parses an ISO 8601 date, with an optional time after a T
// or a space, and an optional offset: a time without one is taken as it
// is, a time with an offset other than 0 keeps its calendar fields, in a
// location of that offset.
pub fn parse_iso8601(s string) !Time {
	if s == '' {
		return error_invalid_time(0, 'datetime string is empty')
	}
	ti := s.index_('T')
	parts := if ti != -1 { [s[..ti], s[ti + 1..]] } else { s.split(' ') }
	if !(parts.len == 1 || parts.len == 2) {
		return error_invalid_time(12, 'malformed date')
	}
	year, month, day := parse_iso8601_date(parts[0])!
	mut hour, mut minute, mut sec, mut ns, mut off, mut is_local := 0, 0, 0, 0, i64(0), true
	if parts.len == 2 {
		hour, minute, sec, ns, off, is_local = parse_iso8601_time(parts[1])!
	}
	t := new_checked(Time{
		year:       year
		month:      month
		day:        day
		hour:       hour
		minute:     minute
		second:     sec
		nanosecond: ns
	})!
	if is_local {
		return t
	}
	if off != 0 {
		return fixed_offset_time(t, int(-off))
	}
	return unix_nanosecond(t.unix, t.nanosecond)
}

// parse_http_header_string parses an HTTP date, see parse_rfc2616.
pub fn parse_http_header_string(s string) !Time {
	return parse_rfc2616(s)
}

// parse_rfc2616 parses an HTTP date, of RFC 1123, Sun, 06 Nov 1994
// 08:49:37 GMT, of RFC 850, Sunday, 06-Nov-94 08:49:37 GMT, with the
// latest year at most 50 years from now, or of asctime(), Sun Nov  6
// 08:49:37 1994.
pub fn parse_rfc2616(s string) !Time {
	if s == '' {
		return error_invalid_time(0, 'datetime string is empty')
	}
	mut f := s.replace_each(['GMT', '', 'Monday', '', 'Tuesday', '', 'Wednesday', '', 'Thursday',
		'', 'Friday', '', 'Saturday', '', 'Sunday', '', 'Mon', '', 'Tue', '', 'Wed', '', 'Thu', '',
		'Fri', '', 'Sat', '', 'Sun', '', '-', ' ', ',', ''])
	f = single_spaces(f)
	if r := parse_format(f, 'DD MMM YYYY HH:mm:ss') {
		return r
	}
	if f.len == 'DD MMM YY HH:mm:ss'.len {
		if r := parse_format(f[..7] + '20' + f[7..], 'DD MMM YYYY HH:mm:ss') {
			return rfc850_date(r, utc())
		}
	}
	if r := parse_format(f, 'MMM D HH:mm:ss YYYY') {
		return r
	}
	return error('unable to parse date: "${f}"')
}

// rfc850_date gives the date `parsed`, whose year is in 2000 to 2099, the
// latest year with its last two digits that is at most 50 years after
// `current`.
fn rfc850_date(parsed Time, current Time) !Time {
	limit := current.year + 50
	mut year := limit / 100 * 100 + parsed.year % 100
	if year == limit {
		date := Time{
			...parsed
			year: 2000
			unix: 0
		}
		cutoff := Time{
			...current
			year: 2000
			unix: 0
		}
		if date > cutoff {
			year -= 100
		}
	} else if year > limit {
		year -= 100
	}
	return new_checked(Time{
		...parsed
		year: year
		unix: 0
	})
}

// single_spaces returns `s` without spaces at its ends, and with single
// spaces where it has several.
fn single_spaces(s string) string {
	mut out := []u8{cap: s.len}
	mut space := false
	for c in s.trim_space() {
		if c == ` ` {
			if !space {
				out << c
				space = true
			}
		} else {
			out << c
			space = false
		}
	}
	return out.bytestr()
}

// parse_rfc2822 parses an RFC 2822 date and time, such as
// Sun, 06 Nov 1994 08:49:37 +0100, with optional comments, day of the
// week, seconds and zone: a time with an offset other than 0 keeps its
// calendar fields, in a location of that offset.
pub fn parse_rfc2822(s string) !Time {
	if s == '' {
		return error_invalid_time(0, 'datetime string is empty')
	}
	mut weekday := ''
	mut rest := s
	if comma := s.index(',') {
		name := s[..comma].trim_space()
		if name.len > 0 && name.bytes().all(it.is_letter()) {
			weekday = name
			rest = s[comma + 1..]
		}
	}
	rest = rfc2822_uncomment(rest) or { return error_invalid_time(11, 'unbalanced comment') }
	mut fields := rest.fields()
	if weekday == '' && fields.len > 0 && fields[0].len > 0 && fields[0][0].is_letter() {
		weekday = fields[0]
		fields = fields[1..].clone()
	}
	if fields.len < 4 {
		return error_invalid_time(1, 'datetime string must have a day, a month, a year and a time')
	}
	if fields.len > 5 {
		return error_invalid_time(11, 'unexpected text after the time zone')
	}
	day := rfc2822_number(fields[0], 1, 2) or {
		return error_invalid_time(5, 'invalid day: ${fields[0]}')
	}
	if day < 1 {
		return error_invalid_time(5, 'invalid day: ${fields[0]}')
	}
	month := rfc2822_name(months_string, fields[1]) or {
		return error_invalid_time(2, 'invalid month format')
	}
	mut year := rfc2822_number(fields[2], 2, 9) or {
		return error_invalid_time(3, 'invalid year: ${fields[2]}')
	}
	if fields[2].len == 2 {
		year += if year < 50 { 2000 } else { 1900 }
	} else if fields[2].len == 3 {
		year += 1900
	} else if year < 1900 {
		return error_invalid_time(3, 'the year must be 1900 or later')
	}
	hms := fields[3].split(':')
	if hms.len != 2 && hms.len != 3 {
		return error_invalid_time(9, 'time must be in the form of hh:mm or hh:mm:ss')
	}
	mut clock := [0, 0, 0]
	for i, part in hms {
		clock[i] = rfc2822_number(part, 2, 2) or {
			return error_invalid_time(9, 'time must be in the form of hh:mm or hh:mm:ss')
		}
	}
	validate_time_bounds(clock[0], clock[1], clock[2], 0) or {
		return error_invalid_time(6, err.msg())
	}
	mut off := 0
	if fields.len > 4 {
		off = rfc2822_zone(fields[4]) or {
			return error_invalid_time(10, 'invalid time zone: ${fields[4]}')
		}
	}
	wall := new_checked(Time{
		year:   year
		month:  month + 1
		day:    day
		hour:   clock[0]
		minute: clock[1]
		second: clock[2]
	})!
	if weekday != '' {
		wday := rfc2822_name(days_string, weekday) or {
			return error_invalid_time(12, 'invalid day of the week: ${weekday}')
		}
		if wday + 1 != wall.day_of_week() {
			return error_invalid_time(12, 'the day of the week does not match the date')
		}
	}
	if off == 0 {
		return wall
	}
	return fixed_offset_time(wall, off)
}

fn rfc2822_escaped(s string, i int) bool {
	mut n := 0
	for j := i - 1; j >= 0 && s[j] == `\\`; j-- {
		n++
	}
	return n % 2 == 1
}

// rfc2822_uncomment returns `s` without the comments in parentheses at its
// end, or none for unbalanced ones.
fn rfc2822_uncomment(s string) ?string {
	mut t := s.trim_space()
	for t.ends_with(')') && !rfc2822_escaped(t, t.len - 1) {
		mut depth := 0
		mut i := t.len - 1
		for ; i >= 0; i-- {
			if (t[i] != `(` && t[i] != `)`) || rfc2822_escaped(t, i) {
				continue
			}
			if t[i] == `)` {
				depth++
			} else {
				depth--
				if depth == 0 {
					break
				}
			}
		}
		if i < 0 {
			return none
		}
		t = t[..i].trim_space()
	}
	return t
}

fn rfc2822_number(s string, min int, max int) ?int {
	if s.len < min || s.len > max {
		return none
	}
	mut n := 0
	for c in s {
		if !c.is_digit() {
			return none
		}
		n = n * 10 + int(c - `0`)
	}
	return n
}

// rfc2822_name returns the index of the three letters `name` in `names`,
// without regard to case.
fn rfc2822_name(names string, name string) ?int {
	if name.len != 3 {
		return none
	}
	lower := name.to_lower()
	for i := 0; i < names.len; i += 3 {
		if names[i..i + 3].to_lower() == lower {
			return i / 3
		}
	}
	return none
}

fn rfc2822_zone(zone string) ?int {
	if zone.len == 5 && (zone[0] == `+` || zone[0] == `-`) {
		hours := rfc2822_number(zone[1..3], 2, 2)?
		minutes := rfc2822_number(zone[3..], 2, 2)?
		if minutes > 59 {
			return none
		}
		off := (hours * 60 + minutes) * seconds_per_minute
		return if zone[0] == `-` { -off } else { off }
	}
	hours := match zone.to_upper() {
		'UT', 'GMT' {
			0
		}
		'EDT' {
			-4
		}
		'EST', 'CDT' {
			-5
		}
		'CST', 'MDT' {
			-6
		}
		'MST', 'PDT' {
			-7
		}
		'PST' {
			-8
		}
		else {
			// The military zones, which RFC 2822 has as 0.
			if zone.len == 1 && zone[0].is_letter() && zone.to_upper() != 'J' {
				0
			} else {
				return none
			}
		}
	}
	return hours * seconds_per_hour
}

// parse_format parses `s` in the format `format`, whose tokens are YYYY,
// YY, M, MM, MMM, MMMM, D, DD, d, c, dd, ddd, dddd, H, HH, h, hh, k, kk,
// m, mm, s, ss, A and a; other characters must be as they are.
pub fn parse_format(s string, format string) !Time {
	if s == '' {
		return error_invalid_time(0, 'datetime string is empty')
	}
	mut p := DateTimeParser{
		datetime: s
		format:   format
	}
	return p.parse()
}

struct DateTimeParser {
	datetime string
	format   string
mut:
	pos int
}

fn (p &DateTimeParser) at(chars string) bool {
	return p.pos + chars.len <= p.datetime.len && p.datetime[p.pos..p.pos + chars.len] == chars
}

fn (mut p DateTimeParser) int_of(n int) !int {
	end := p.pos + n
	if end > p.datetime.len {
		return error('end of string')
	}
	mut v := 0
	for i in p.pos .. end {
		c := p.datetime[i]
		if c < `0` || c > `9` {
			return error('expected int, found: ${p.datetime[p.pos..end]}')
		}
		v = v * 10 + int(c - `0`)
	}
	p.pos = end
	return v
}

fn (mut p DateTimeParser) int_between(min int, max int, leading_zero bool) !int {
	start := p.pos
	mut end := start
	for _ in 0 .. max + 1 - min {
		if end >= p.datetime.len || p.datetime[end] < `0` || p.datetime[end] > `9` {
			break
		}
		end++
	}
	if end - start < min {
		return error('expected int with a minimum length of ${min}, found: ${end - start}')
	}
	if !leading_zero && p.datetime[start] == `0` {
		return error('0 is not allowed for this format')
	}
	mut v := 0
	for i in start .. end {
		v = v * 10 + int(p.datetime[i] - `0`)
	}
	p.pos = end
	return v
}

// number reads a number of one or two digits, without a leading zero
// unless `leading_zero`, or of two digits.
fn (mut p DateTimeParser) number(short bool, leading_zero bool) !int {
	if short {
		return p.int_between(1, 2, leading_zero)
	}
	return p.int_of(2)
}

fn (mut p DateTimeParser) literal(must string) ! {
	start := p.pos
	end := p.pos + must.len
	if end > p.datetime.len {
		return error('end of string')
	}
	ok := p.at(must)
	p.pos = end
	if !ok {
		return error('invalid string: "${p.datetime[start..end]}"!="${must}" at: ${p.pos}')
	}
}

// name_index returns the index of the name of `names` at the position, in
// which every name has `n` characters, or all of them for 0.
fn (mut p DateTimeParser) name_index(names []string, n int) ?int {
	for i, name in names {
		v := if n == 0 { name } else { name[..n] }
		if p.at(v) {
			p.pos += v.len
			return i
		}
	}
	return none
}

fn (mut p DateTimeParser) parse() !Time {
	mut year := 0
	mut month := 0
	mut day := 0
	mut hour := 0
	mut minute := 0
	mut sec := 0
	mut meridiem := ''
	mut tokens := []string{}
	mut start := 0
	for i := 1; i <= p.format.len; i++ {
		if i == p.format.len || p.format[i] != p.format[i - 1] {
			tokens << p.format[start..i]
			start = i
		}
	}
	for token in tokens {
		match token {
			'YYYY' {
				year = p.int_of(4) or {
					return error_invalid_time(0, 'end of string reached before the full year was specified')
				}
			}
			'YY' {
				year = now().year / 100 * 100 + p.int_of(2) or {
					return error_invalid_time(0, 'end of string reached before the full year was specified')
				}
			}
			'M', 'MM' {
				month = p.number(token.len == 1, false) or {
					return error_invalid_time(0, 'end of string reached before the month was specified')
				}
				if month < 1 || month > 12 {
					return error_invalid_time(0, if token == 'M' {
						'month must be  between 1 and 12'
					} else {
						'month must be  between 01 and 12'
					})
				}
			}
			'MMM' {
				i := p.name_index(long_months[..], 3) or {
					return error_invalid_time(0, 'invalid three letter month, at: ${p.pos}')
				}
				month = i + 1
			}
			'MMMM' {
				i := p.name_index(long_months[..], 0) or {
					return error_invalid_time(0, 'invalid month name, at: ${p.pos}')
				}
				month = i + 1
			}
			'D' {
				day = p.int_between(1, 2, false) or {
					return error_invalid_time(0, 'end of string reached before the day was specified')
				}
				if day < 1 || day > 31 {
					return error_invalid_time(0, 'day must be  between 1 and 31')
				}
			}
			'DD' {
				day = p.int_of(2) or {
					return error_invalid_time(0, 'end of string reached before the month was specified')
				}
				if day < 1 || day > 31 {
					return error_invalid_time(0, 'day must be  between 01 and 31')
				}
			}
			'd', 'c' {
				p.int_of(1)!
			}
			'dd' {
				p.name_index(long_days[..], 2) or {
					return error_invalid_time(0, 'invalid two letter weekday, at: ${p.pos}')
				}
			}
			'ddd' {
				p.name_index(long_days[..], 3) or {
					return error_invalid_time(0, 'invalid three letter weekday, at: ${p.pos}')
				}
			}
			'dddd' {
				p.name_index(long_days[..], 0) or {
					return error_invalid_time(0, 'invalid weekday, at: ${p.pos}')
				}
			}
			'H', 'h', 'k', 'HH', 'hh', 'kk' {
				hour = p.number(token.len == 1, true) or {
					return error_invalid_time(0, 'end of string reached before hours where specified')
				}
				if hour < 0 || hour > 23 {
					return error_invalid_time(0, if token.len == 1 {
						'hour must be  between 0 and 23'
					} else {
						'hour must be  between 00 and 23'
					})
				}
			}
			'm', 'mm' {
				minute = p.number(token.len == 1, true) or {
					return error_invalid_time(0, 'end of string reached before minutes where specified')
				}
				if minute < 0 || minute > 59 {
					return error_invalid_time(0, if token == 'm' {
						'minute must be between 0 and 59'
					} else {
						'minute must be between 00 and 59'
					})
				}
			}
			's', 'ss' {
				sec = p.number(token.len == 1, true) or {
					return error_invalid_time(0, 'end of string reached before seconds where specified')
				}
				if sec < 0 || sec > 59 {
					return error_invalid_time(0, if token == 's' {
						'second must be between 0 and 59'
					} else {
						'second must be between 00 and 59'
					})
				}
			}
			'A', 'a' {
				if p.pos + 2 > p.datetime.len {
					return error_invalid_time(0, 'end of string reached before AM/PM was specified')
				}
				meridiem = p.datetime[p.pos..p.pos + 2]
				p.pos += 2
				if (token == 'A' && meridiem != 'AM' && meridiem != 'PM')
					|| (token == 'a' && meridiem != 'am' && meridiem != 'pm') {
					return error_invalid_time(0, 'invalid AM/PM marker: ${meridiem}')
				}
			}
			else {
				p.literal(token) or { return error_invalid_time(0, '${err}') }
			}
		}
	}
	if p.pos != p.datetime.len {
		return error_invalid_time(0, 'extra text: ${p.datetime[p.pos..]}')
	}
	if meridiem != '' {
		if hour < 1 || hour > 12 {
			return error_invalid_time(0, 'hour must be between 1 and 12 with AM/PM')
		}
		hour = hour % 12 + if meridiem == 'PM' || meridiem == 'pm' { 12 } else { 0 }
	}
	if month == 2 {
		if day > (if is_leap_year(year) { 29 } else { 28 }) {
			return error_invalid_time(0, 'February has only 28 days in the given year')
		}
	} else if day == 31 && month != 0 && month !in [1, 3, 5, 7, 8, 10, 12] {
		return error_invalid_time(0, '${long_months[month - 1]} has only 30 days')
	}
	return new(Time{
		year:   year
		month:  month
		day:    day
		hour:   hour
		minute: minute
		second: sec
	})
}
