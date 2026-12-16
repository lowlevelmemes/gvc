// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
//
// Module time provides time measurement, durations, dates and sleeping.
module time

// Duration is a length of time, in nanoseconds.
pub type Duration = i64

pub const nanosecond = Duration(1)
pub const microsecond = Duration(1000 * nanosecond)
pub const millisecond = Duration(1000 * microsecond)
pub const second = Duration(1000 * millisecond)
pub const minute = Duration(60 * second)
pub const hour = Duration(60 * minute)
pub const infinite = Duration(i64(9223372036854775807))

// nanoseconds returns the duration as an integer number of nanoseconds.
pub fn (d Duration) nanoseconds() i64 {
	return i64(d)
}

// microseconds returns the duration as an integer number of microseconds.
pub fn (d Duration) microseconds() i64 {
	return i64(d) / 1000
}

// milliseconds returns the duration as an integer number of milliseconds.
pub fn (d Duration) milliseconds() i64 {
	return i64(d) / 1000000
}

// seconds returns the duration as a floating point number of seconds.
pub fn (d Duration) seconds() f64 {
	return f64(i64(d)) / 1e9
}

// minutes returns the duration as a floating point number of minutes.
pub fn (d Duration) minutes() f64 {
	return f64(i64(d)) / 6e10
}

// hours returns the duration as a floating point number of hours.
pub fn (d Duration) hours() f64 {
	return f64(i64(d)) / 3.6e12
}

// days returns the duration as a floating point number of days.
pub fn (d Duration) days() f64 {
	return f64(i64(d)) / 8.64e13
}

// times returns the duration multiplied by `x`.
pub fn (d Duration) times(x f64) Duration {
	return Duration(i64(f64(i64(d)) * x))
}

fn duration_pad2(n u64) string {
	return if n < 10 { '0' + n.str() } else { n.str() }
}

fn duration_pad3(n u64) string {
	if n < 10 {
		return '00' + n.str()
	}
	if n < 100 {
		return '0' + n.str()
	}
	return n.str()
}

// str returns the duration as h:mm:ss, m:ss.mmm, s.mmms, ms.uuums,
// us.nnnus or nns, depending on its size.
pub fn (d Duration) str() string {
	mut sign := ''
	mut t := u64(i64(d))
	if i64(d) < 0 {
		sign = '-'
		t = u64(-(i64(d) + 1)) + 1
	}
	hr := t / u64(i64(hour))
	t -= hr * u64(i64(hour))
	mn := t / u64(i64(minute))
	t -= mn * u64(i64(minute))
	sec := t / u64(i64(second))
	t -= sec * u64(i64(second))
	ms := t / u64(i64(millisecond))
	t -= ms * u64(i64(millisecond))
	us := t / u64(i64(microsecond))
	t -= us * u64(i64(microsecond))
	ns := t
	if hr > 0 {
		return sign + hr.str() + ':' + duration_pad2(mn) + ':' + duration_pad2(sec)
	}
	if mn > 0 {
		return sign + mn.str() + ':' + duration_pad2(sec) + '.' + duration_pad3(ms)
	}
	if sec > 0 {
		return sign + sec.str() + '.' + duration_pad3(ms) + 's'
	}
	if ms > 0 {
		return sign + ms.str() + '.' + duration_pad3(us) + 'ms'
	}
	if us > 0 {
		return sign + us.str() + '.' + duration_pad3(ns) + 'us'
	}
	return sign + ns.str() + 'ns'
}

// debug returns a detailed breakdown of the duration.
pub fn (d Duration) debug() string {
	mut res := []string{}
	mut x := i64(d)
	mut sign := ''
	if x < 0 {
		sign = '- '
		x = -x
	}
	days := x / (24 * i64(hour))
	x -= days * 24 * i64(hour)
	if days > 0 {
		res << '${days}days'
	}
	units := [i64(hour), i64(minute), i64(second), i64(millisecond), i64(microsecond)]
	names := ['h', 'm', 's', 'ms', 'us']
	for i, u in units {
		n := x / u
		x -= n * u
		if n > 0 {
			res << '${n}${names[i]}'
		}
	}
	if x > 0 {
		res << '${x}ns'
	}
	return 'Duration: ${sign}${res.join(', ')}'
}
