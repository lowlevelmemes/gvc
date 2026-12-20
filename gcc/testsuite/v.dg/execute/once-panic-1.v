// What runs a function once, or a number of times, is not left locked by one
// that panics, which counts as run.
// { dg-do run }
// { dg-output-file "once-panic-1.out" }

import sync

fn once(mut o sync.Once) {
	defer {
		if msg := recover() {
			println('recovered ${msg}')
		}
	}
	o.do(fn () {
		println('runs')
		panic('first')
	})
	println('after')
}

fn times(mut m sync.ManyTimes) {
	defer {
		if msg := recover() {
			println('recovered ${msg}')
		}
	}
	m.do(fn () {
		panic('again')
	})
	println('after')
}

fn main() {
	mut o := sync.new_once()
	once(mut o)
	once(mut o)
	mut m := sync.new_many_times(2)
	times(mut m)
	times(mut m)
	times(mut m)
}
