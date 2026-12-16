// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module time

@[params]
pub struct StopWatchOptions {
pub:
	auto_start bool = true
}

// StopWatch measures elapsed time with the monotonic clock.
pub struct StopWatch {
mut:
	elapsed u64
pub mut:
	start u64
	end   u64
}

// new_stopwatch returns a new StopWatch, started unless `auto_start` is
// false.
pub fn new_stopwatch(opts StopWatchOptions) StopWatch {
	mut initial := u64(0)
	if opts.auto_start {
		initial = sys_mono_now()
	}
	return StopWatch{
		elapsed: 0
		start:   initial
		end:     0
	}
}

// start starts the stopwatch, or resumes it after pause.
pub fn (mut t StopWatch) start() {
	t.start = sys_mono_now()
	t.end = 0
}

// restart restarts the stopwatch from zero.
pub fn (mut t StopWatch) restart() {
	t.start = sys_mono_now()
	t.end = 0
	t.elapsed = 0
}

// stop stops the stopwatch.
pub fn (mut t StopWatch) stop() {
	t.end = sys_mono_now()
}

// pause pauses the stopwatch, keeping the time elapsed so far.
pub fn (mut t StopWatch) pause() {
	if t.start > 0 {
		if t.end == 0 {
			t.elapsed += sys_mono_now() - t.start
		} else {
			t.elapsed += t.end - t.start
		}
	}
	t.start = 0
}

// elapsed returns the time measured by the stopwatch.
pub fn (t StopWatch) elapsed() Duration {
	if t.start > 0 {
		if t.end == 0 {
			return Duration(i64(sys_mono_now() - t.start + t.elapsed))
		}
		return Duration(i64(t.end - t.start + t.elapsed))
	}
	return Duration(i64(t.elapsed))
}
