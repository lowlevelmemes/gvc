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
		return t.get_fmt_time_str(.hhmm24)
	}
	if t.year == n.year {
		return t.get_fmt_str(.space, .hhmm24, .mmmd)
	}
	return t.format()
}

// clean12 returns `t` as h:mm a.m. when it is today, as Jan 1 h:mm a.m. in
// the current year, and as YYYY-MM-DD HH:mm otherwise.
pub fn (t Time) clean12() string {
	n := now()
	if t.month == n.month && t.year == n.year && t.day == n.day {
		return t.get_fmt_time_str(.hhmm12)
	}
	if t.year == n.year {
		return t.get_fmt_str(.space, .hhmm12, .mmmd)
	}
	return t.format()
}

// http_header_string returns `t` as an HTTP date, such as
// Sun, 06 Nov 1994 08:49:37 GMT: a time in a location in UTC, but a local
// time as it is, as the official module has it.
pub fn (t Time) http_header_string() string {
	mut buf := []u8{cap: http_date_len}
	t.push_to_http_header(mut buf)
	return buf.bytestr()
}

// utc_string returns `t` in UTC as Sun, 6 Nov 1994 08:49:37 UTC.
@[deprecated: 'use `http_header_string()` instead']
@[deprecated_after: '2026-09-30']
pub fn (t Time) utc_string() string {
	u := if t.has_location() { t.local_to_utc() } else { t }
	return '${u.weekday_str()}, ${u.day} ${u.smonth()} ${u.year} ${u.hour:02}:${u.minute:02}:${u.second:02} UTC'
}

// http_date_len is the length of an HTTP date.
pub const http_date_len = 29

// write_http_header writes `t` as an HTTP date to the `dst_len` bytes at
// `dst`, which must be at least http_date_len.
@[unsafe]
pub fn (t Time) write_http_header(dst &u8, dst_len int) ! {
	if dst_len < http_date_len {
		return error('time.write_http_header: dst_len must be >= 29')
	}
	u := if t.has_location() { t.local_to_utc() } else { t }
	day := long_days[clamp_int(u.day_of_week() - 1, 0, 6)]
	month := if u.month >= 1 && u.month <= 12 {
		months_string[(u.month - 1) * 3..u.month * 3]
	} else {
		'---'
	}
	text := '${day[..3]}, ${digits_no_pad(u.day, 2)} ${month} ${digits_no_pad(u.year, 4)} ${digits_no_pad(u.hour,
		2)}:${digits_no_pad(u.minute, 2)}:${digits_no_pad(u.second, 2)} GMT'
	unsafe { vmemcpy(dst, text.str, http_date_len) }
}

// update_http_header updates the HTTP date at `dst`, written for the Unix
// time `last_unix`, to `now_unix`: only the digits that change, or all of
// it on another day.
@[unsafe]
pub fn update_http_header(dst &u8, dst_len int, last_unix i64, now_unix i64) ! {
	if dst_len < http_date_len {
		return error('time.update_http_header: dst_len must be >= 29')
	}
	if now_unix == last_unix {
		return
	}
	if last_unix <= 0 || now_unix <= 0 || now_unix / 86400 != last_unix / 86400 {
		unsafe { unix(now_unix).write_http_header(dst, dst_len)! }
		return
	}
	tod := int(now_unix % 86400)
	unsafe {
		put_2_digits(dst + 23, tod % 60)
		if now_unix / 60 != last_unix / 60 {
			put_2_digits(dst + 20, (tod / 60) % 60)
			if now_unix / 3600 != last_unix / 3600 {
				put_2_digits(dst + 17, tod / 3600)
			}
		}
	}
}

@[unsafe]
fn put_2_digits(dst &u8, v int) {
	unsafe {
		dst[0] = u8(`0` + v / 10)
		dst[1] = u8(`0` + v % 10)
	}
}

// push_to_http_header appends `t` as an HTTP date to `buffer`.
pub fn (t Time) push_to_http_header(mut buffer []u8) {
	mut buf := [29]u8{}
	unsafe {
		t.write_http_header(&buf[0], 29) or {}
		buffer.push_many(&buf[0], 29)
	}
}

fn clamp_int(x int, a int, b int) int {
	return if x < a {
		a
	} else if x > b {
		b
	} else {
		x
	}
}

// digits_no_pad returns the `size` last decimal digits of `value`, with
// zeros before them, as the official module writes the fields of dates:
// a negative value is all zeros.
fn digits_no_pad(value int, size int) string {
	mut buf := []u8{len: size, init: `0`}
	mut n := value
	mut i := size - 1
	for n > 0 && i >= 0 {
		buf[i] = u8(n % 10) + `0`
		n /= 10
		i--
	}
	return buf.bytestr()
}

// FormatTime is the format of the time of day of get_fmt_time_str.
pub enum FormatTime {
	hhmm12
	hhmm24
	hhmmss12
	hhmmss24
	hhmmss24_milli
	hhmmss24_micro
	hhmmss24_nano
	no_time
}

// FormatDate is the format of the date of get_fmt_date_str.
pub enum FormatDate {
	ddmmyy
	ddmmyyyy
	mmddyy
	mmddyyyy
	mmmd
	mmmdd
	mmmddyy
	mmmddyyyy
	no_date
	yyyymmdd
	yymmdd
}

// FormatDelimiter is what separates the parts of the dates of
// get_fmt_date_str.
pub enum FormatDelimiter {
	dot
	hyphen
	slash
	space
	no_delimiter
}

// get_fmt_time_str returns the time of day of `t` in the format
// `fmt_time`.
pub fn (t Time) get_fmt_time_str(fmt_time FormatTime) string {
	if fmt_time == .no_time {
		return ''
	}
	tp := if t.hour > 11 { 'p.m.' } else { 'a.m.' }
	h12 := if t.hour > 12 {
		t.hour - 12
	} else if t.hour == 0 {
		12
	} else {
		t.hour
	}
	return match fmt_time {
		.hhmm12 { '${h12}:${t.minute:02d} ${tp}' }
		.hhmm24 { '${t.hour:02d}:${t.minute:02d}' }
		.hhmmss12 { '${h12}:${t.minute:02d}:${t.second:02d} ${tp}' }
		.hhmmss24 { '${t.hour:02d}:${t.minute:02d}:${t.second:02d}' }
		.hhmmss24_milli { '${t.hour:02d}:${t.minute:02d}:${t.second:02d}.${(t.nanosecond / 1_000_000):03d}' }
		.hhmmss24_micro { '${t.hour:02d}:${t.minute:02d}:${t.second:02d}.${(t.nanosecond / 1_000):06d}' }
		// As in the official module, with six digits.
		.hhmmss24_nano { '${t.hour:02d}:${t.minute:02d}:${t.second:02d}.${t.nanosecond:06d}' }
		else { 'unknown enumeration ${fmt_time}' }
	}
}

// get_fmt_date_str returns the date of `t` in the format `fmt_date`, its
// parts separated by `fmt_dlmtr`.
pub fn (t Time) get_fmt_date_str(fmt_dlmtr FormatDelimiter, fmt_date FormatDate) string {
	if fmt_date == .no_date {
		return ''
	}
	month := t.smonth()
	year := '${(t.year % 100):02d}'
	res := match fmt_date {
		.ddmmyy { '${t.day:02d}|${t.month:02d}|${year}' }
		.ddmmyyyy { '${t.day:02d}|${t.month:02d}|${t.year:04d}' }
		.mmddyy { '${t.month:02d}|${t.day:02d}|${year}' }
		.mmddyyyy { '${t.month:02d}|${t.day:02d}|${t.year:04d}' }
		.mmmd { '${month}|${t.day}' }
		.mmmdd { '${month}|${t.day:02d}' }
		.mmmddyy { '${month}|${t.day:02d}|${year}' }
		.mmmddyyyy { '${month}|${t.day:02d}|${t.year:04d}' }
		.yyyymmdd { '${t.year:04d}|${t.month:02d}|${t.day:02d}' }
		.yymmdd { '${year}|${t.month:02d}|${t.day:02d}' }
		else { 'unknown enumeration ${fmt_date}' }
	}
	del := match fmt_dlmtr {
		.dot { '.' }
		.hyphen { '-' }
		.slash { '/' }
		.space { ' ' }
		.no_delimiter { '' }
	}
	return res.replace('|', del)
}

// get_fmt_str returns the date and the time of day of `t` in the formats
// `fmt_date` and `fmt_time`.
pub fn (t Time) get_fmt_str(fmt_dlmtr FormatDelimiter, fmt_time FormatTime, fmt_date FormatDate) string {
	if fmt_date == .no_date {
		return t.get_fmt_time_str(fmt_time)
	}
	if fmt_time == .no_time {
		return t.get_fmt_date_str(fmt_dlmtr, fmt_date)
	}
	return '${t.get_fmt_date_str(fmt_dlmtr, fmt_date)} ${t.get_fmt_time_str(fmt_time)}'
}

// str returns `t` as YYYY-MM-DD HH:mm:ss.
pub fn (t Time) str() string {
	return t.format_ss()
}
