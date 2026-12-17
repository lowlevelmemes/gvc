// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module time

// Weekday is a day of the week, Monday first.
pub enum Weekday {
	monday = 1
	tuesday
	wednesday
	thursday
	friday
	saturday
	sunday = 7
}

// weekday returns the day of the week of `t`.
pub fn (t Time) weekday() Weekday {
	return unsafe { Weekday(day_of_week(t.year, t.month, t.day)) }
}

// days_from_unix_epoch returns the number of days from 1970-01-01 to the
// date, negative before.
pub fn days_from_unix_epoch(year int, month int, day int) int {
	return int(days_from_civil(year, month, day))
}

// days_from_unix_epoch returns the number of days from 1970-01-01 to the
// date of `t`.
pub fn (t Time) days_from_unix_epoch() int {
	return days_from_unix_epoch(t.year, t.month, t.day)
}

// date_from_days_after_unix_epoch returns the date `days` days after
// 1970-01-01, at midnight.
pub fn date_from_days_after_unix_epoch(days int) Time {
	y, m, d := civil_from_days(i64(days))
	return Time{
		year:  y
		month: m
		day:   d
	}
}

// add_date returns `t` with `years`, `months` and `days` added, the day
// first cut to the length of its new month.
pub fn (t Time) add_date(years int, months int, days int) Time {
	if years == 0 && months == 0 && days == 0 {
		return t
	}
	mut year := t.year + years + (t.month - 1 + months) / 12
	mut month := (t.month - 1 + months) % 12
	if month < 0 {
		month += 12
		year--
	}
	month++
	dim := days_in_month(month, year) or { 0 }
	day := if t.day > dim { dim } else { t.day }
	y, m, d := civil_from_days(days_from_civil(year, month, day) + i64(days))
	cal := new(Time{
		year:       y
		month:      m
		day:        d
		hour:       t.hour
		minute:     t.minute
		second:     t.second
		nanosecond: t.nanosecond
		is_local:   t.is_local
	})
	if loc := t.location() {
		// The same wall clock time on the new date, with the offset of the
		// location then, but in the hour that a change of offset skips.
		wall := cal.local_unix()
		before := loc.offset_at(t.unix()) or { panic(err.msg()) }
		mut instant := wall - i64(before)
		after := loc.offset_at(instant) or { panic(err.msg()) }
		if after != before {
			adjusted := wall - i64(after)
			if (loc.offset_at(adjusted) or { panic(err.msg()) }) == after {
				instant = adjusted
			}
		}
		return loc.unix_nanosecond_to_local(instant, t.nanosecond) or { panic(err.msg()) }
	}
	return cal
}

// week_of_year returns the ISO 8601 week number of `t`, from 1 to 53.
pub fn (t Time) week_of_year() int {
	thursday := date_from_days_after_unix_epoch(t.days_from_unix_epoch() + 4 - t.day_of_week())
	return (thursday.year_day() - 1) / 7 + 1
}

// clock returns the time of the monotonic clock in milliseconds.
pub fn clock() i64 {
	return i64(sys_mono_now() / 1_000_000)
}

// unix_now returns the number of seconds since 1970-01-01 UTC.
pub fn unix_now() i64 {
	return C.__v_glue_wall_time_ns() / 1_000_000_000
}

// unix_nanosecond returns the UTC time `abs_unix_timestamp` seconds and
// `nanosecond` nanoseconds after 1970-01-01.
pub fn unix_nanosecond(abs_unix_timestamp i64, nanosecond int) Time {
	secs := abs_unix_timestamp + floor_div_i64(i64(nanosecond), 1_000_000_000)
	ns := int(i64(nanosecond) - floor_div_i64(i64(nanosecond), 1_000_000_000) * 1_000_000_000)
	return time_from(secs, ns, 0, false)
}

// unix_microsecond returns the UTC time `epoch` seconds and `microsecond`
// microseconds after 1970-01-01.
pub fn unix_microsecond(epoch i64, microsecond int) Time {
	secs := floor_div_i64(i64(microsecond), 1_000_000)
	return unix_nanosecond(epoch + secs, int((i64(microsecond) - secs * 1_000_000) * 1000))
}

// local_unix returns the seconds since 1970-01-01 of the wall clock time
// of `t`: for a time in a location, its instant plus the offset there.
pub fn (t Time) local_unix() i64 {
	if t.has_location() {
		off := t.loc.offset_at(t.unix) or {
			if t.loc.zones.len > 0 { t.loc.zones[0].offset } else { 0 }
		}
		return t.unix + i64(off)
	}
	return time_with_unix(t).unix
}

// is_utc returns whether `t` is in UTC: neither local nor in a location.
pub fn (t Time) is_utc() bool {
	return !t.is_local && !t.has_location()
}

// as_utc returns `t` taken as UTC, without changing its wall clock time.
pub fn (t Time) as_utc() Time {
	return Time{
		...t
		is_local: false
	}
}

// as_local returns `t` taken as local, without changing its wall clock
// time.
pub fn (t Time) as_local() Time {
	return Time{
		...t
		is_local: true
	}
}

// local_to_utc returns the local time `t` in UTC, with the offset of local
// time now, or `t` if it is not local; a time in a location becomes UTC.
pub fn (t Time) local_to_utc() Time {
	if t.has_location() {
		return unix_nanosecond(t.unix, t.nanosecond)
	}
	if !t.is_local {
		return t
	}
	return Time{
		...t.add(i64(-offset()) * second)
		is_local: false
	}
}

// utc_to_local returns the UTC time `u` as a local time, with the offset
// of local time now, or `u` if it is local or in a location.
pub fn (u Time) utc_to_local() Time {
	if u.has_location() || u.is_local {
		return u
	}
	return Time{
		...u.add(i64(offset()) * second)
		is_local: true
	}
}

// sys_milliseconds returns `d` in milliseconds for system calls: 0 for a
// negative one, and -1, no limit, past max_i32 milliseconds.
pub fn (d Duration) sys_milliseconds() int {
	if d > 2147483647 * millisecond {
		return -1
	}
	if d <= 0 {
		return 0
	}
	return int(d / millisecond)
}

// relative_parts returns the seconds between `t` and now, and the
// prefix and suffix of a relative time.
fn (t Time) relative_parts() (i64, string, string) {
	secs := now().unix() - t.unix()
	if secs < 0 {
		return -secs, 'in ', ''
	}
	return secs, '', ' ago'
}

// relative returns how long ago or how long from now `t` is, in words:
// 'now', '5 minutes ago', 'in 2 days', 'last Jan 5', '3 years ago'.
pub fn (t Time) relative() string {
	secs, prefix, suffix := t.relative_parts()
	if secs < seconds_per_minute / 2 {
		return 'now'
	}
	mut n := i64(0)
	mut unit := ''
	if secs < seconds_per_hour {
		n, unit = secs / seconds_per_minute, 'minute'
	} else if secs < seconds_per_day {
		n, unit = secs / seconds_per_hour, 'hour'
	} else if secs < seconds_per_week {
		n, unit = secs / seconds_per_day, 'day'
	} else if secs < seconds_per_day * days_in_year {
		return if prefix == 'in ' { 'on ${t.md()}' } else { 'last ${t.md()}' }
	} else {
		n, unit = secs / seconds_per_day / days_in_year, 'year'
	}
	plural := if n == 1 { '' } else { 's' }
	return '${prefix}${n} ${unit}${plural}${suffix}'
}

// relative_short returns how long ago or how long from now `t` is, in
// short: 'now', '5m ago', 'in 2d', '3y ago'.
pub fn (t Time) relative_short() string {
	secs, prefix, suffix := t.relative_parts()
	if secs < seconds_per_minute / 2 {
		return 'now'
	}
	n, unit := if secs < seconds_per_hour {
		secs / seconds_per_minute, 'm'
	} else if secs < seconds_per_day {
		secs / seconds_per_hour, 'h'
	} else if secs < seconds_per_day * days_in_year {
		secs / seconds_per_day, 'd'
	} else {
		secs / seconds_per_day / days_in_year, 'y'
	}
	return '${prefix}${n}${unit}${suffix}'
}
