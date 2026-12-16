// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module time

// format returns `t` as YYYY-MM-DD HH:mm.
pub fn (t Time) format() string {
	return '${t.year:04}-${t.month:02}-${t.day:02} ${t.hour:02}:${t.minute:02}'
}

// format_ss returns `t` as YYYY-MM-DD HH:mm:ss.
pub fn (t Time) format_ss() string {
	return '${t.year:04}-${t.month:02}-${t.day:02} ${t.hour:02}:${t.minute:02}:${t.second:02}'
}

// format_ss_milli returns `t` as YYYY-MM-DD HH:mm:ss.123.
pub fn (t Time) format_ss_milli() string {
	return '${t.format_ss()}.${t.nanosecond / 1000000:03}'
}

// format_ss_micro returns `t` as YYYY-MM-DD HH:mm:ss.123456.
pub fn (t Time) format_ss_micro() string {
	return '${t.format_ss()}.${t.nanosecond / 1000:06}'
}

// format_ss_nano returns `t` as YYYY-MM-DD HH:mm:ss.123456789.
pub fn (t Time) format_ss_nano() string {
	return '${t.format_ss()}.${t.nanosecond:09}'
}

// format_rfc3339 returns `t`, in UTC, as YYYY-MM-DDTHH:mm:ss.123Z.
pub fn (t Time) format_rfc3339() string {
	u := t.utc()
	return '${u.year:04}-${u.month:02}-${u.day:02}T${u.hour:02}:${u.minute:02}:${u.second:02}.${u.nanosecond / 1000000:03}Z'
}

// format_rfc3339_micro returns `t`, in UTC, with microseconds.
pub fn (t Time) format_rfc3339_micro() string {
	u := t.utc()
	return '${u.year:04}-${u.month:02}-${u.day:02}T${u.hour:02}:${u.minute:02}:${u.second:02}.${u.nanosecond / 1000:06}Z'
}

// format_rfc3339_nano returns `t`, in UTC, with nanoseconds.
pub fn (t Time) format_rfc3339_nano() string {
	u := t.utc()
	return '${u.year:04}-${u.month:02}-${u.day:02}T${u.hour:02}:${u.minute:02}:${u.second:02}.${u.nanosecond:09}Z'
}

// hhmm returns the time of day of `t` as HH:mm.
pub fn (t Time) hhmm() string {
	return '${t.hour:02}:${t.minute:02}'
}

// hhmmss returns the time of day of `t` as HH:mm:ss.
pub fn (t Time) hhmmss() string {
	return '${t.hour:02}:${t.minute:02}:${t.second:02}'
}

// hhmm12 returns the time of day of `t` as h:mm AM/PM.
pub fn (t Time) hhmm12() string {
	mut am := 'AM'
	mut hour := t.hour
	if t.hour > 11 {
		am = 'PM'
	}
	if t.hour > 12 {
		hour = hour - 12
	} else if t.hour == 0 {
		hour = 12
	}
	return '${hour}:${t.minute:02} ${am}'
}

// ymmdd returns the date of `t` as YYYY-MM-DD.
pub fn (t Time) ymmdd() string {
	return '${t.year:04}-${t.month:02}-${t.day:02}'
}

// ddmmy returns the date of `t` as DD.MM.YYYY.
pub fn (t Time) ddmmy() string {
	return '${t.day:02}.${t.month:02}.${t.year:04}'
}

// md returns the date of `t` as Jan 1.
pub fn (t Time) md() string {
	return '${t.smonth()} ${t.day}'
}

// clean returns `t` as HH:mm when it is today, as Jan 1 HH:mm in the
// current year, and as YYYY-MM-DD HH:mm otherwise.
pub fn (t Time) clean() string {
	n := now()
	if t.month == n.month && t.year == n.year && t.day == n.day {
		return t.hhmm()
	}
	if t.year == n.year {
		return '${t.smonth()} ${t.day} ${t.hhmm()}'
	}
	return t.format()
}

// http_header_string returns `t`, in UTC, as an HTTP date.
pub fn (t Time) http_header_string() string {
	u := t.utc()
	return '${u.weekday_str()}, ${u.day:02} ${u.smonth()} ${u.year:04} ${u.hour:02}:${u.minute:02}:${u.second:02} GMT'
}

// utc_string returns `t`, in UTC, as Fri Dec 25 00:00:00 2020 UTC.
pub fn (t Time) utc_string() string {
	u := t.utc()
	return '${u.weekday_str()} ${u.smonth()} ${u.day} ${u.hour:02}:${u.minute:02}:${u.second:02} ${u.year} UTC'
}

// str returns `t` as YYYY-MM-DD HH:mm:ss.
pub fn (t Time) str() string {
	return t.format_ss()
}

fn parse_digits(s string, start int, n int) !int {
	if start + n > s.len {
		return error('invalid time format')
	}
	mut v := 0
	for i in start .. start + n {
		c := s[i]
		if c < `0` || c > `9` {
			return error('invalid time format')
		}
		v = v * 10 + int(c - `0`)
	}
	return v
}

fn check_date(year int, month int, day int, hour int, minute int, second int) ! {
	if month < 1 || month > 12 {
		return error('invalid month')
	}
	dim := days_in_month(month, year)!
	if day < 1 || day > dim {
		return error('invalid day')
	}
	if hour > 23 || minute > 59 || second > 59 {
		return error('invalid time')
	}
}

// parse parses a UTC time in the format YYYY-MM-DD HH:mm:ss.
pub fn parse(s string) !Time {
	if s.len < 19 || s[4] != `-` || s[7] != `-` || s[10] != ` ` || s[13] != `:`
		|| s[16] != `:` {
		return error('invalid time format: ${s}')
	}
	year := parse_digits(s, 0, 4)!
	month := parse_digits(s, 5, 2)!
	day := parse_digits(s, 8, 2)!
	hour := parse_digits(s, 11, 2)!
	minute := parse_digits(s, 14, 2)!
	sec := parse_digits(s, 17, 2)!
	check_date(year, month, day, hour, minute, sec)!
	return Time.new(Time{
		year:   year
		month:  month
		day:    day
		hour:   hour
		minute: minute
		second: sec
	})
}

// parse_rfc3339 parses a time in the RFC 3339 format,
// YYYY-MM-DDTHH:mm:ss[.fff](Z|+hh:mm|-hh:mm), or a date YYYY-MM-DD.
pub fn parse_rfc3339(s string) !Time {
	if s.len < 10 || s[4] != `-` || s[7] != `-` {
		return error('invalid RFC 3339 time: ${s}')
	}
	year := parse_digits(s, 0, 4)!
	month := parse_digits(s, 5, 2)!
	day := parse_digits(s, 8, 2)!
	if s.len == 10 {
		check_date(year, month, day, 0, 0, 0)!
		return Time.new(Time{
			year:  year
			month: month
			day:   day
		})
	}
	if s.len < 19 || (s[10] != `T` && s[10] != `t` && s[10] != ` `) || s[13] != `:`
		|| s[16] != `:` {
		return error('invalid RFC 3339 time: ${s}')
	}
	hour := parse_digits(s, 11, 2)!
	minute := parse_digits(s, 14, 2)!
	sec := parse_digits(s, 17, 2)!
	check_date(year, month, day, hour, minute, sec)!
	mut i := 19
	mut nanos := 0
	if i < s.len && s[i] == `.` {
		i++
		mut digits := 0
		for i < s.len && s[i] >= `0` && s[i] <= `9` {
			if digits < 9 {
				nanos = nanos * 10 + int(s[i] - `0`)
				digits++
			}
			i++
		}
		for digits < 9 {
			nanos *= 10
			digits++
		}
	}
	mut offset := 0
	if i < s.len {
		c := s[i]
		if c == `Z` || c == `z` {
			i++
		} else if c == `+` || c == `-` {
			oh := parse_digits(s, i + 1, 2)!
			if i + 3 >= s.len || s[i + 3] != `:` {
				return error('invalid RFC 3339 time: ${s}')
			}
			om := parse_digits(s, i + 4, 2)!
			offset = (oh * 60 + om) * 60
			if c == `-` {
				offset = -offset
			}
			i += 6
		}
	}
	if i != s.len {
		return error('invalid RFC 3339 time: ${s}')
	}
	base := Time.new(Time{
		year:       year
		month:      month
		day:        day
		hour:       hour
		minute:     minute
		second:     sec
		nanosecond: nanos
	})
	return unix_nano(base.unix_nano() - i64(offset) * 1000000000)
}

// parse_iso8601 is parse_rfc3339.
pub fn parse_iso8601(s string) !Time {
	return parse_rfc3339(s)
}
