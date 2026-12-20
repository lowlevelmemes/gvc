// A local that a thread gets a reference to outlives its function.
// { dg-do run }

import time

fn push(mut a []int) {
	time.sleep(10 * time.millisecond)
	a << 5
	assert a == [1, 2, 3, 5]
}

fn put(mut m map[string]int) {
	time.sleep(10 * time.millisecond)
	m['x'] = 5
	assert m.len == 2 && m['a'] == 1
}

struct Job {
mut:
	n int
	s string
}

fn (mut j Job) run() {
	time.sleep(10 * time.millisecond)
	j.n++
	j.s += 'done'
	assert j.n == 8 && j.s == 'xdone'
}

fn forward(mut a []int) thread {
	return spawn push(mut a)
}

fn start_push() thread {
	mut a := [1, 2, 3]
	return spawn push(mut a)
}

fn start_forward() thread {
	mut a := [1, 2, 3]
	return forward(mut a)
}

fn start_value(f fn (mut []int)) thread {
	mut a := [1, 2, 3]
	return spawn f(mut a)
}

fn start_map() thread {
	mut m := {
		'a': 1
	}
	return spawn put(mut m)
}

fn start_method() thread {
	mut j := &Job{7, 'x'}
	return spawn j.run()
}

fn overwrite(n int) int {
	b := [256]int{init: n}
	mut t := 0
	for x in b {
		t += x
	}
	return t
}

fn main() {
	ts := [start_push(), start_forward(), start_value(push), start_map(),
		start_method()]
	assert overwrite(0x1234) == 256 * 0x1234
	ts.wait()
}
