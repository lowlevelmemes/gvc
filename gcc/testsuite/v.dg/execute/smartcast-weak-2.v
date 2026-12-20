// { dg-do run }
// { dg-output-file "smartcast-weak-2.out" }
// A condition that tests again what a block assigned to narrows it as a whole,
// as with the official compiler.

type Sum = map[string]int | string

struct Hold {
mut:
	s Sum
}

fn again(s Sum, c bool) {
	mut h := Hold{s}
	if mut h.s is map[string]int {
		if c {
			h.s = Sum({
				'b': 2
			})
		}
		if h.s is map[string]int {
			println(h.s)
		}
		println(h.s)
	}
}

fn guard(s Sum, c bool) {
	mut h := Hold{s}
	if mut h.s is map[string]int {
		if c {
			h.s = Sum({
				'b': 2
			})
		}
		if h.s !is map[string]int {
			return
		}
		println(h.s)
	}
}

fn asserted(s Sum, c bool) {
	mut h := Hold{s}
	if mut h.s is map[string]int {
		if c {
			h.s = Sum({
				'b': 2
			})
		}
		assert h.s is map[string]int
		println(h.s)
	}
}

fn main() {
	m := Sum({
		'a': 1
	})
	again(m, true)
	again(m, false)
	guard(m, true)
	asserted(m, true)
}
