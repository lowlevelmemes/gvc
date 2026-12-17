// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module sync

import time

// Timer sends the time on its channel `c` once, when its duration passed,
// unless it is stopped first.
pub struct Timer {
	stop chan bool
	done chan bool
pub:
	c chan time.Time
}

// new_timer returns a running timer that sends on `c` after `duration`.
pub fn new_timer(duration time.Duration) &Timer {
	t := &Timer{
		c:    chan time.Time{}
		stop: chan bool{}
		done: chan bool{}
	}
	spawn run_timer(duration, t.c, t.stop, t.done)
	return t
}

fn run_timer(duration time.Duration, c chan time.Time, stop chan bool, done chan bool) {
	defer {
		done.close()
	}
	select {
		_ := <-stop {
			return
		}
		duration {}
	}
	now := time.now()
	select {
		_ := <-stop {}
		c <- now {}
	}
}

// stop stops the timer.  It reports whether the timer was still running:
// false if it sent the time already.
pub fn (t &Timer) stop() bool {
	mut stopped := false
	select {
		t.stop <- true {
			stopped = true
		}
		_ := <-t.done {}
	}
	return stopped
}
