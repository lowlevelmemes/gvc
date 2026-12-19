// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module time

import strconv

fn C.__v_strftime(fmt string, unix_seconds i64) string

// absolute_zero_year is the year of the smallest Unix time.
pub const absolute_zero_year = i64(-292277022399)
pub const days_per_400_years = days_in_year * 400 + 97
pub const days_per_100_years = days_in_year * 100 + 24
pub const days_per_4_years = days_in_year * 4 + 1

// days_before are the days of a common year before each month, and in it.
pub const days_before = [0, 31, 31 + 28, 31 + 28 + 31, 31 + 28 + 31 + 30, 31 + 28 + 31 + 30 + 31,
	31 + 28 + 31 + 30 + 31 + 30, 31 + 28 + 31 + 30 + 31 + 30 + 31,
	31 + 28 + 31 + 30 + 31 + 30 + 31 + 31, 31 + 28 + 31 + 30 + 31 + 30 + 31 + 31 + 30,
	31 + 28 + 31 + 30 + 31 + 30 + 31 + 31 + 30 + 31,
	31 + 28 + 31 + 30 + 31 + 30 + 31 + 31 + 30 + 31 + 30,
	31 + 28 + 31 + 30 + 31 + 30 + 31 + 31 + 30 + 31 + 30 + 31]!

// C.tm is C's broken down time.
pub struct C.tm {
pub mut:
	tm_sec    i32
	tm_min    i32
	tm_hour   i32
	tm_mday   i32
	tm_mon    i32
	tm_year   i32
	tm_wday   i32
	tm_yday   i32
	tm_isdst  i32
	tm_gmtoff int
	// Not in the declaration of the official compiler, which takes the size of
	// the struct from C: what C writes must have its place.
	tm_zone voidptr
}

// C.timespec is C's time in seconds and nanoseconds.
pub struct C.timespec {
pub mut:
	tv_sec  i64
	tv_nsec i64
}

// C.time_t counts seconds.
type C.time_t = i64

pub struct C.timeval {
pub:
	tv_sec  u64
	tv_usec u64
}

// Functions of the C library that a program which imports time can call
// without declaring them itself, as with the official V compiler.

fn C.time(t &C.time_t) C.time_t
fn C.localtime(t &C.time_t) &C.tm
fn C.localtime_r(t &C.time_t, tm &C.tm)
fn C.gmtime(t &C.time_t) &C.tm
fn C.gmtime_r(t &C.time_t, res &C.tm) &C.tm
fn C.timegm(&C.tm) C.time_t
fn C.strftime(buf &char, maxsize uint, const_format &char, const_tm &C.tm) uint
fn C.nanosleep(req &C.timespec, rem &C.timespec) i32

// portable_timegm returns the Unix time of the UTC time `t`, as C's timegm
// does, its month taken modulo 12.
pub fn portable_timegm(t &C.tm) i64 {
	mut year := int(t.tm_year) + 1900
	mut month := int(t.tm_mon)
	if month > 11 {
		year += month / 12
		month %= 12
	} else if month < 0 {
		years := (11 - month) / 12
		year -= years
		month += 12 * years
	}
	days := i64(days_from_unix_epoch(year, month + 1, int(t.tm_mday)))
	return 60 * (60 * (24 * days + i64(t.tm_hour)) + i64(t.tm_min)) + i64(t.tm_sec)
}

// timespec returns the time `d` after now, as a C.timespec.
pub fn (d Duration) timespec() C.timespec {
	ns := C.__v_glue_wall_time_ns()
	mut ts := C.timespec{
		tv_sec:  floor_div_i64(ns, 1_000_000_000)
		tv_nsec: ns - floor_div_i64(ns, 1_000_000_000) * 1_000_000_000
	}
	ts.tv_sec += d / second
	ts.tv_nsec += d % second
	// As in the official module, a whole second of nanoseconds stays.
	if ts.tv_nsec > i64(second) {
		ts.tv_nsec -= i64(second)
		ts.tv_sec++
	}
	return ts
}

// strftime returns `t` in the format `fmt` of C's strftime: its calendar
// fields, and for a time in a location its zone for %Z, %z and %s.
pub fn (t Time) strftime(fmt string) string {
	mut f := fmt
	mut secs := t.unix
	if loc := t.location() {
		zone := loc.zone_at(t.unix) or { Zone{} }
		f = strftime_zone_format(fmt, zone.name, strftime_offset(zone.offset), t.unix.str())
		secs = t.local_unix()
	}
	return C.__v_strftime(f, secs)
}

// strftime_zone_format returns `fmt` with its conversions %Z, %z and %s,
// with their flags and widths, replaced by `zone`, `offset` and `unix`.
fn strftime_zone_format(fmt string, zone string, offset string, unix_ string) string {
	mut out := []u8{cap: fmt.len}
	mut i := 0
	for i < fmt.len {
		if fmt[i] != `%` || i + 1 >= fmt.len {
			out << fmt[i]
			i++
			continue
		}
		start := i
		i++
		mut pad := ` `
		mut upper := false
		mut lower := false
		for i < fmt.len {
			match fmt[i] {
				`-`, `_` { pad = ` ` }
				`0` { pad = `0` }
				`^` { upper = true }
				`#` { lower = true }
				else { break }
			}
			i++
		}
		mut width := 0
		for i < fmt.len && fmt[i] >= `0` && fmt[i] <= `9` {
			width = width * 10 + int(fmt[i] - `0`)
			i++
		}
		if i < fmt.len && (fmt[i] == `E` || fmt[i] == `O`) {
			i++
		}
		if i >= fmt.len {
			out << fmt[start..].bytes()
			break
		}
		mut value := match fmt[i] {
			`Z` {
				zone
			}
			`z` {
				offset
			}
			`s` {
				unix_
			}
			else {
				out << fmt[start..i + 1].bytes()
				i++
				continue
			}
		}
		if upper {
			value = value.to_upper()
		}
		if lower {
			value = value.to_lower()
		}
		if value.len < width {
			value = (if pad == `0` { '0' } else { ' ' }).repeat(width - value.len) + value
		}
		out << value.replace('%', '%%').bytes()
		i++
	}
	return out.bytestr()
}

fn strftime_offset(offset int) string {
	sign := if offset < 0 { '-' } else { '+' }
	a := if offset < 0 { -offset } else { offset }
	return '${sign}${a / seconds_per_hour:02}${(a % seconds_per_hour) / seconds_per_minute:02}'
}

// from_json_number sets `t` to the Unix time `raw_number`.
pub fn (mut t Time) from_json_number(raw_number string) ! {
	t = unix(raw_number.i64())
}

// from_json_string sets `t` to the ISO 8601 or RFC 3339 date, or the Unix
// time, of the JSON string `raw_string`, with or without its quotes.
pub fn (mut t Time) from_json_string(raw_string string) ! {
	raw := if raw_string.len >= 2 && raw_string[0] == `"` && raw_string[raw_string.len - 1] == `"` {
		raw_string[1..raw_string.len - 1]
	} else {
		raw_string
	}
	if raw.len >= 10 && raw[4] == `-` && raw[7] == `-` {
		t = parse_iso8601(raw)!
		return
	}
	if raw.len == 24 && raw[23] == `Z` && raw[10] == `T` {
		t = parse_rfc3339(raw)!
		return
	}
	start := if raw.len > 0 && raw[0] == `-` { 1 } else { 0 }
	mut digits := raw.len > start
	for c in raw[start..] {
		if c < `0` || c > `9` {
			digits = false
			break
		}
	}
	if digits {
		t = unix(strconv.common_parse_int(raw, 10, 64, true, true)!)
		return
	}
	return error('Expected iso8601/rfc3339/unix time but got: ${raw_string}')
}

// to_json returns `t` as a JSON string, in the RFC 3339 format.
pub fn (t Time) to_json() string {
	return '"' + t.format_rfc3339() + '"'
}

// Ticker sends the time on its channel `c` at regular intervals, as long
// as there is room on it, until it is stopped.
pub struct Ticker {
pub:
	c chan Time
mut:
	stop_ch chan bool
	done_ch chan bool
	mu      voidptr
}

// new_ticker returns a ticker of the positive interval `d`.
pub fn new_ticker(d Duration) &Ticker {
	if d <= 0 {
		panic('non-positive interval for new_ticker')
	}
	t := &Ticker{
		c:       chan Time{cap: 1}
		stop_ch: chan bool{}
		done_ch: chan bool{}
		mu:      C.__v_mutex_new()
	}
	spawn ticker_loop(t.c, t.stop_ch, t.done_ch, d, sys_mono_now())
	return t
}

fn ticker_loop(output chan Time, stop chan bool, done chan bool, d Duration, started u64) {
	defer {
		done.close()
	}
	mut next := started + u64(d)
	for {
		current := sys_mono_now()
		wait := if current < next { Duration(next - current) } else { Duration(0) }
		select {
			_ := <-stop {
				return
			}
			wait {}
		}
		tick := sys_mono_now()
		if tick < next {
			continue
		}
		select {
			output <- now() {}
			else {}
		}
		next = tick + u64(d) - (tick - next) % u64(d)
	}
}

// stop stops the ticker, and takes the tick that it may have left on its
// channel.
pub fn (mut t Ticker) stop() {
	C.__v_mutex_lock(t.mu)
	defer {
		C.__v_mutex_unlock(t.mu)
	}
	if !t.stop_ch.closed {
		t.stop_ch.close()
	}
	_ := <-t.done_ch
	select {
		_ := <-t.c {}
		else {}
	}
}

// Timer sends the time on its channel `c` once, after its duration, unless
// it is stopped before.
pub struct Timer {
pub:
	c chan Time
mut:
	stop_ch chan chan bool
	done_ch chan bool
	mu      voidptr
}

fn run_timer(d Duration, output chan Time, stop chan chan bool, done chan bool) {
	defer {
		done.close()
	}
	select {
		reply := <-stop {
			reply <- true
			return
		}
		d {}
	}
	select {
		reply := <-stop {
			reply <- true
		}
		output <- now() {}
	}
}

// new_timer returns a timer of the duration `d`.
pub fn new_timer(d Duration) &Timer {
	t := &Timer{
		c:       chan Time{cap: 1}
		stop_ch: chan chan bool{}
		done_ch: chan bool{}
		mu:      C.__v_mutex_new()
	}
	spawn run_timer(d, t.c, t.stop_ch, t.done_ch)
	return t
}

fn (mut t Timer) stop_locked() bool {
	reply := chan bool{cap: 1}
	mut active := false
	select {
		t.stop_ch <- reply {
			active = <-reply
		}
		_ := <-t.done_ch {}
	}
	_ := <-t.done_ch
	select {
		_ := <-t.c {}
		else {}
	}
	return active
}

// stop stops the timer, and tells whether it was running.
pub fn (mut t Timer) stop() bool {
	C.__v_mutex_lock(t.mu)
	defer {
		C.__v_mutex_unlock(t.mu)
	}
	return t.stop_locked()
}

// reset stops the timer and starts it again with the duration `d`, and
// tells whether it was running.
pub fn (mut t Timer) reset(d Duration) bool {
	C.__v_mutex_lock(t.mu)
	defer {
		C.__v_mutex_unlock(t.mu)
	}
	active := t.stop_locked()
	t.stop_ch = chan chan bool{}
	t.done_ch = chan bool{}
	spawn run_timer(d, t.c, t.stop_ch, t.done_ch)
	return active
}
