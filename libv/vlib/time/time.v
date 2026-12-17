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

// Time is a point in time, broken down into calendar fields.  As in the
// official module, `unix` holds the seconds since the epoch of the
// calendar fields: of the wall clock for local times, and the instant for
// times in a location.
pub struct Time {
	unix i64
	loc  &Location = unsafe { nil }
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

// time_from makes a Time of the instant `secs` seconds after the epoch,
// in UTC or in local time `offset` seconds east of it.
fn time_from(secs i64, nsec int, offset int, is_local bool) Time {
	s := secs + i64(offset)
	days := floor_div_i64(s, 86400)
	rem := s - days * 86400
	y, m, d := civil_from_days(days)
	return Time{
		unix:       s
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

// check_new_time checks the calendar fields of `t`, where a month or a day
// of 0 stands for 1.
fn check_new_time(t Time) ! {
	month := if t.month == 0 { 1 } else { t.month }
	day := if t.day == 0 { 1 } else { t.day }
	if t.year < -9999 || t.year > 9999 {
		return error('invalid time: year must be between -9999 and 9999')
	}
	if month < 1 || month > 12 {
		return error('invalid time: month must be between 1 and 12')
	}
	max_day := month_days[month - 1] + if month == 2 && is_leap_year(t.year) { 1 } else { 0 }
	if day < 1 || day > max_day {
		return error('invalid time: day must be between 1 and ${max_day} for year ${t.year}, month ${month}')
	}
	if t.hour < 0 || t.hour > 23 {
		return error('invalid time: hour must be between 0 and 23')
	}
	if t.minute < 0 || t.minute > 59 {
		return error('invalid time: minute must be between 0 and 59')
	}
	if t.second < 0 || t.second > 59 {
		return error('invalid time: second must be between 0 and 59')
	}
	if t.nanosecond < 0 || t.nanosecond >= 1_000_000_000 {
		return error('invalid time: nanosecond must be between 0 and 999999999')
	}
}

// fields_unix returns the seconds since the epoch of the calendar fields of
// `t`, a month or day of 0 standing for 1.
fn fields_unix(t Time) i64 {
	month := if t.month == 0 { 1 } else { t.month }
	day := if t.day == 0 { 1 } else { t.day }
	return days_from_civil(t.year, month, day) * seconds_per_day + i64(t.hour) * 3600 +
		i64(t.minute) * 60 + i64(t.second)
}

// time_with_unix returns `t` with the seconds of its calendar fields, if
// it has none and no location.
fn time_with_unix(t Time) Time {
	if t.has_location() || t.unix != 0 {
		return t
	}
	return Time{
		...t
		month: if t.month == 0 { 1 } else { t.month }
		day:   if t.day == 0 { 1 } else { t.day }
		unix:  fields_unix(t)
	}
}

// new_checked is Time.new, but with an error for fields that are not a
// valid date and time.
fn new_checked(t Time) !Time {
	check_new_time(t)!
	return Time.new(t)
}

// Time.new completes `t`, whose calendar fields are set, with the seconds
// since the epoch of them; it panics for fields that are not a valid date
// and time.
pub fn Time.new(t Time) Time {
	check_new_time(t) or { panic(err.msg()) }
	return time_with_unix(Time{
		...t
		month: if t.month == 0 { 1 } else { t.month }
		day:   if t.day == 0 { 1 } else { t.day }
	})
}

// new is Time.new.
pub fn new(t Time) Time {
	return Time.new(t)
}

// unix returns the Unix time of `t`, in seconds.
pub fn (t Time) unix() i64 {
	if t.has_location() {
		return t.unix
	}
	return time_with_unix(t.local_to_utc()).unix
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
	return t.unix == 0 && t.year == 0 && t.month == 0 && t.day == 0 && t.hour == 0 && t.minute == 0
		&& t.second == 0 && t.nanosecond == 0 && !t.is_local
}

// add returns `t` plus the duration `d`: for a local time, the same wall
// clock time later, whose Unix time is computed again when it is needed.
pub fn (t Time) add(d Duration) Time {
	mut ns := i64(t.nanosecond) + d.nanoseconds()
	base := if t.has_location() { t.unix } else { t.local_unix() }
	mut secs := base + ns / second
	ns %= second
	if ns < 0 {
		secs--
		ns += second
	}
	res := unix_nanosecond(secs, int(ns))
	if t.has_location() {
		return t.loc.unix_nanosecond_to_local(res.unix, res.nanosecond) or {
			Time{
				...res
				loc:  t.loc
				unix: res.unix
			}
		}
	}
	if t.is_local {
		return Time{
			...res
			is_local: true
			unix:     0
		}
	}
	return res
}

// add_seconds returns `t` plus `seconds` seconds.
pub fn (t Time) add_seconds(seconds int) Time {
	return time_with_unix(t).add(i64(seconds) * second)
}

// add_days returns `t` plus `days` days.
pub fn (t Time) add_days(days int) Time {
	return time_with_unix(t).add(i64(days) * 24 * hour)
}

// - returns the duration between two times.
pub fn (lhs Time) - (rhs Time) Duration {
	return i64(lhs.unix() - rhs.unix()) * second + lhs.nanosecond - rhs.nanosecond
}

// == reports whether two times are the same: two times in locations at the
// same instant, or two times not in one with the same wall clock time,
// both local or both UTC.
pub fn (lhs Time) == (rhs Time) bool {
	if lhs.has_location() != rhs.has_location() {
		return false
	}
	if lhs.has_location() {
		return lhs.nanosecond == rhs.nanosecond && lhs.unix() == rhs.unix()
	}
	return lhs.nanosecond == rhs.nanosecond && lhs.is_local == rhs.is_local
		&& lhs.local_unix() == rhs.local_unix()
}

// < reports whether `lhs` is before `rhs`.
pub fn (lhs Time) < (rhs Time) bool {
	l := lhs.unix()
	r := rhs.unix()
	return l < r || (l == r && lhs.nanosecond < rhs.nanosecond)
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
	return t.local_to_utc()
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
	return 'Time{ year: ${t.year:04} month: ${t.month:02} day: ${t.day:02} hour: ${t.hour:02} minute: ${t.minute:02} second: ${t.second:02} nanosecond: ${t.nanosecond:09} unix: ${t.unix:07} is_local: ${t.is_local} }'
}
