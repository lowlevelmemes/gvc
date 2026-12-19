// The same where a panic unwinds a function, and where one of them panics.
// { dg-do run }
// { dg-output-file "defer-fn-panic-1.out" }

fn loops() {
	defer {
		if r := recover() {
			println('recovered ${r}')
		}
	}
	for i in 0 .. 3 {
		defer(fn) {
			println('fn defer')
		}
		defer {
			println('block ${i}')
		}
	}
	panic('after the loop')
}

fn again() {
	defer {
		println('outer ${recover() or { 'nothing' }}')
	}
	if true {
		defer(fn) {
			println('still runs')
		}
		defer(fn) {
			panic('in a defer')
		}
	}
	println('body')
}

fn value(register bool) int {
	if register {
		defer(fn) {
			if r := recover() {
				println('got ${r}')
			}
		}
	}
	if register {
		panic('here')
	}
	return 3
}

fn main() {
	loops()
	again()
	println(value(true))
	println(value(false))
	f := fn () {
		for _ in 0 .. 2 {
			defer(fn) {
				println('in a closure')
			}
		}
	}
	f()
}
