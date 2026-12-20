// A signal handler may allocate and make closures, whatever the thread that it
// interrupts does.
// { dg-do run }

import os
import time

fn C.setitimer(which i32, new_value voidptr, old_value voidptr) i32

@[heap]
struct Log {
mut:
	count int
	kept  []string
}

__global log = &Log{}

fn handler(_ os.Signal) {
	log.count++
	mut s := []string{}
	for i in 0 .. 5 {
		s << 'handled ${log.count} ${i}'
	}
	last := fn [s] () string {
		return s[4]
	}
	if log.kept.len < 2000 {
		log.kept << last()
	}
}

fn timer(micros i64) {
	t := [i64(0), micros, 0, micros]!
	unsafe { C.setitimer(0, &t, nil) }
}

fn main() {
	os.signal_opt(.alrm, handler)!
	// Until 3000 signals came, or for three seconds where the clock of the
	// system ticks too slowly for that.
	sw := time.new_stopwatch()
	timer(60)
	mut keep := [][]string{}
	mut round := 0
	for log.count < 3000 && sw.elapsed() < 3 * time.second {
		mut a := []string{}
		for i in 0 .. 40 {
			a << 'item ${round} ${i}'
		}
		n := a.len
		len := fn [n] () int {
			return n
		}
		assert len() == 40
		keep << a
		if keep.len > 200 {
			keep.delete(0)
		}
		round++
	}
	timer(0)
	assert log.count > 0
	first := round - keep.len
	for n, a in keep {
		for i, s in a {
			assert s == 'item ${first + n} ${i}'
		}
	}
	for i, s in log.kept {
		assert s == 'handled ${i + 1} 4'
	}
}
