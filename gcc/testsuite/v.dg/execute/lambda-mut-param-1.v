// A lambda's parameter may be `mut`: one of a `mut` parameter of the
// function type refers to the caller's value, and another one is the
// lambda's own copy, which it may change.  A lambda of no result may end
// in an `if`.
module main

struct Window {
mut:
	calls   int
	on_init fn (mut w Window)        = unsafe { nil }
	cb      fn (mut w Window, x int) = unsafe { nil }
}

fn (mut w Window) run() {
	w.on_init(mut w)
	w.cb(mut w, w.calls)
}

fn (mut w Window) bump() {
	w.calls++
}

fn main() {
	mut window := Window{
		on_init: |mut w| w.bump()
		cb:      |mut w, mut y| unsafe {
			y += 10
			if y == 11 {
				w.calls += y
			}
		}
	}
	window.run()
	println(window.calls)
}

// { dg-do run }
// { dg-output-file "lambda-mut-param-1.out" }
