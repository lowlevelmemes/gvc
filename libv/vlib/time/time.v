// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module time

fn C.__v_glue_time_ns() i64
fn C.__v_glue_wall_time_ns() i64
fn C.__v_glue_sleep_ns(ns i64)
fn C.__v_glue_utc_offset(unix i64) i32

pub const days_string = 'MonTueWedThuFriSatSun'
pub const long_days = ['Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday',
	'Sunday']!
pub const month_days = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]!
pub const months_string = 'JanFebMarAprMayJunJulAugSepOctNovDec'
pub const long_months = ['January', 'February', 'March', 'April', 'May', 'June', 'July',
	'August', 'September', 'October', 'November', 'December']!
pub const seconds_per_minute = 60
pub const seconds_per_hour = 60 * seconds_per_minute
pub const seconds_per_day = 24 * seconds_per_hour
pub const seconds_per_week = 7 * seconds_per_day
pub const days_in_year = 365

// Time is a point in time, broken down into calendar fields.
pub struct Time {
	unix i64
pub:
	year       int
	month      int
	day        int
	hour       int
	minute     int
	second     int
	nanosecond int
	is_local   bool
}

// days_from_civil returns the number of days since 1970-01-01.
fn days_from_civil(year int, month int, day int) i64 {
	y := i64(if month <= 2 { year - 1 } else { year })
	era := (if y >= 0 { y } else { y - 399 }) / 400
	yoe := y - era * 400
	m := i64(month)
	doy := (153 * (if m > 2 { m - 3 } else { m + 9 }) + 2) / 5 + i64(day) - 1
	doe := yoe * 365 + yoe / 4 - yoe / 100 + doy
	return era * 146097 + doe - 719468
}

// civil_from_days returns the year, month and day of a day number.
fn civil_from_days(days i64) (int, int, int) {
	z := days + 719468
	era := (if z >= 0 { z } else { z - 146096 }) / 146097
	doe := z - era * 146097
	yoe := (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365
	y := yoe + era * 400
	doy := doe - (365 * yoe + yoe / 4 - yoe / 100)
	mp := (5 * doy + 2) / 153
	d := doy - (153 * mp + 2) / 5 + 1
	m := if mp < 10 { mp + 3 } else { mp - 9 }
	return int(if m <= 2 { y + 1 } else { y }), int(m), int(d)
}

fn floor_div_i64(a i64, b i64) i64 {
	mut q := a / b
	if (a % b != 0) && ((a < 0) != (b < 0)) {
		q--
	}
	return q
}

// unix_nanos_to_time makes a Time from seconds since the epoch.
fn time_from(secs i64, nsec int, offset int, is_local bool) Time {
	s := secs + i64(offset)
	days := floor_div_i64(s, 86400)
	rem := s - days * 86400
	y, m, d := civil_from_days(days)
	return Time{
		unix:       secs
		year:       y
		month:      m
		day:        d
		hour:       int(rem / 3600)
		minute:     int((rem % 3600) / 60)
		second:     int(rem % 60)
		nanosecond: nsec
		is_local:   is_local
	}
}

// now returns the current local time.
pub fn now() Time {
	ns := C.__v_glue_wall_time_ns()
	secs := floor_div_i64(ns, 1000000000)
	nsec := int(ns - secs * 1000000000)
	return time_from(secs, nsec, int(C.__v_glue_utc_offset(secs)), true)
}

// utc returns the current UTC time.
pub fn utc() Time {
	ns := C.__v_glue_wall_time_ns()
	secs := floor_div_i64(ns, 1000000000)
	nsec := int(ns - secs * 1000000000)
	return time_from(secs, nsec, 0, false)
}

// unix returns the UTC time `epoch` seconds after the Unix epoch.
pub fn unix(epoch i64) Time {
	return time_from(epoch, 0, 0, false)
}

// unix_milli returns the UTC time `ms` milliseconds after the Unix epoch.
pub fn unix_milli(ms i64) Time {
	secs := floor_div_i64(ms, 1000)
	return time_from(secs, int(ms - secs * 1000) * 1000000, 0, false)
}

// unix_micro returns the UTC time `us` microseconds after the Unix epoch.
pub fn unix_micro(us i64) Time {
	secs := floor_div_i64(us, 1000000)
	return time_from(secs, int(us - secs * 1000000) * 1000, 0, false)
}

// unix_nano returns the UTC time `ns` nanoseconds after the Unix epoch.
pub fn unix_nano(ns i64) Time {
	secs := floor_div_i64(ns, 1000000000)
	return time_from(secs, int(ns - secs * 1000000000), 0, false)
}

// Time.new completes `t`, whose calendar fields are set, with its Unix
// time.
pub fn Time.new(t Time) Time {
	days := days_from_civil(t.year, t.month, t.day)
	mut secs := days * 86400 + i64(t.hour) * 3600 + i64(t.minute) * 60 + i64(t.second)
	if t.is_local {
		secs -= i64(C.__v_glue_utc_offset(secs))
	}
	return Time{
		...t
		unix: secs
	}
}

// new is Time.new.
pub fn new(t Time) Time {
	return Time.new(t)
}

// unix returns the Unix time of `t`, in seconds.
pub fn (t Time) unix() i64 {
	if t.unix == 0 && (t.year != 1970 || t.month != 1 || t.day != 1 || t.hour != 0
		|| t.minute != 0 || t.second != 0) && t.year != 0 {
		return Time.new(t).unix
	}
	return t.unix
}

// unix_milli returns the Unix time of `t`, in milliseconds.
pub fn (t Time) unix_milli() i64 {
	return t.unix() * 1000 + i64(t.nanosecond) / 1000000
}

// unix_micro returns the Unix time of `t`, in microseconds.
pub fn (t Time) unix_micro() i64 {
	return t.unix() * 1000000 + i64(t.nanosecond) / 1000
}

// unix_nano returns the Unix time of `t`, in nanoseconds.
pub fn (t Time) unix_nano() i64 {
	return t.unix() * 1000000000 + i64(t.nanosecond)
}

// is_zero reports whether `t` is the zero Time.
pub fn (t Time) is_zero() bool {
	return t.unix == 0 && t.year == 0 && t.month == 0 && t.day == 0 && t.nanosecond == 0
}

// add returns `t` plus the duration `d`.
pub fn (t Time) add(d Duration) Time {
	total := t.unix_nano() + i64(d)
	secs := floor_div_i64(total, 1000000000)
	nsec := int(total - secs * 1000000000)
	offset := if t.is_local { int(C.__v_glue_utc_offset(secs)) } else { 0 }
	return time_from(secs, nsec, offset, t.is_local)
}

// add_seconds returns `t` plus `seconds` seconds.
pub fn (t Time) add_seconds(seconds int) Time {
	return t.add(second * seconds)
}

// add_days returns `t` plus `days` days.
pub fn (t Time) add_days(days int) Time {
	return t.add(hour * 24 * days)
}

// - returns the duration between two times.
pub fn (lhs Time) - (rhs Time) Duration {
	return Duration(lhs.unix_nano() - rhs.unix_nano())
}

// == reports whether two times are the same instant.
pub fn (lhs Time) == (rhs Time) bool {
	return lhs.unix_nano() == rhs.unix_nano()
}

// < reports whether `lhs` is before `rhs`.
pub fn (lhs Time) < (rhs Time) bool {
	return lhs.unix_nano() < rhs.unix_nano()
}

// since returns the time elapsed since `t`.
pub fn since(t Time) Duration {
	return now() - t
}

// until returns the time left until `t`.
pub fn until(t Time) Duration {
	return t - now()
}

// local returns `t` in local time.
pub fn (t Time) local() Time {
	if t.is_local {
		return t
	}
	secs := t.unix()
	return time_from(secs, t.nanosecond, int(C.__v_glue_utc_offset(secs)), true)
}

// utc returns `t` in UTC.
pub fn (t Time) utc() Time {
	if !t.is_local {
		return t
	}
	return time_from(t.unix(), t.nanosecond, 0, false)
}

// offset returns the offset of local time from UTC, in seconds.
pub fn offset() int {
	return int(C.__v_glue_utc_offset(C.__v_glue_wall_time_ns() / 1000000000))
}

// is_leap_year reports whether `year` is a leap year.
pub fn is_leap_year(year int) bool {
	return (year % 4 == 0) && (year % 100 != 0 || year % 400 == 0)
}

// days_in_month returns the number of days in `month` of `year`.
pub fn days_in_month(month int, year int) !int {
	if month > 12 || month < 1 {
		return error('Invalid month: ${month}')
	}
	extra := if month == 2 && is_leap_year(year) { 1 } else { 0 }
	return month_days[month - 1] + extra
}

// day_of_week returns the day of the week of a date, 1 for Monday to 7
// for Sunday.
pub fn day_of_week(y int, m int, d int) int {
	days := days_from_civil(y, m, d)
	// 1970-01-01 was a Thursday.
	mut w := int((days + 3) % 7)
	if w < 0 {
		w += 7
	}
	return w + 1
}

// day_of_week returns the day of the week of `t`, 1 for Monday to 7 for
// Sunday.
pub fn (t Time) day_of_week() int {
	return day_of_week(t.year, t.month, t.day)
}

// year_day returns the day of the year of `t`, from 1.
pub fn (t Time) year_day() int {
	return int(days_from_civil(t.year, t.month, t.day) - days_from_civil(t.year, 1, 1)) + 1
}

// weekday_str returns the abbreviated day name of `t`.
pub fn (t Time) weekday_str() string {
	i := t.day_of_week() - 1
	return days_string[i * 3..(i + 1) * 3]
}

// long_weekday_str returns the day name of `t`.
pub fn (t Time) long_weekday_str() string {
	return long_days[t.day_of_week() - 1]
}

// smonth returns the abbreviated month name of `t`.
pub fn (t Time) smonth() string {
	if t.month <= 0 || t.month > 12 {
		return '---'
	}
	i := t.month - 1
	return months_string[i * 3..(i + 1) * 3]
}

// sys_mono_now returns a monotonic clock reading, in nanoseconds.
pub fn sys_mono_now() u64 {
	return u64(C.__v_glue_time_ns())
}

// ticks returns a monotonic clock reading, in milliseconds.
pub fn ticks() i64 {
	return C.__v_glue_time_ns() / 1000000
}

// sleep pauses the current thread for at least the duration `d`.
pub fn sleep(d Duration) {
	if i64(d) > 0 {
		C.__v_glue_sleep_ns(i64(d))
	}
}

// debug returns a detailed description of `t`.
pub fn (t Time) debug() string {
	return 'Time{ year: ${t.year:04} month: ${t.month:02} day: ${t.day:02} hour: ${t.hour:02} minute: ${t.minute:02} second: ${t.second:02} nanosecond: ${t.nanosecond:09} unix: ${t.unix:07} }'
}
