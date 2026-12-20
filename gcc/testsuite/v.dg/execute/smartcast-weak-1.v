// { dg-do run }
// { dg-output-file "smartcast-weak-1.out" }
// After a block that assigns to what a smart cast narrows, the value is the sum
// or the option again where it is printed, as with the official compiler, but
// not in another branch, nor where nothing was assigned to it.

type Sum = map[string]int | string

struct Hold {
mut:
	s Sum
	o ?int
}

fn new(s Sum) Hold {
	return Hold{
		s: s
		o: 3
	}
}

fn guard(params Sum, c bool) string {
	mut p := params
	if p !is map[string]int {
		return 'early'
	}
	if c {
		if c {
			p = Sum('changed')
		}
	}
	return '${p}'
}

fn value(params Sum, c bool) string {
	mut p := params
	return if c {
		if p !is map[string]int {
			return 'early'
		}
		if c {
			p = Sum('changed')
			if p !is string {
				return 'x'
			}
		}
		'${p}'
	} else {
		'no'
	}
}

fn branches(s Sum, c bool) {
	mut h := new(s)
	if mut h.s is map[string]int {
		if c {
			h.s = Sum('x')
		} else {
			println('else ${h.s}')
		}
		println('after ${h.s}')
		println(typeof(h.s).name)
	}
	if h.o != none {
		if c {
			h.o = none
		}
		println(h.o)
	}
}

fn unassigned(s Sum) {
	mut h := new(s)
	if mut h.s is map[string]int {
		if h.s.len == 1 {
			println('one')
		}
		println(h.s)
		if h.s.len == 1 {
			h.s = Sum({
				'b': 2
			})
		}
		if h.s is map[string]int {
			println(h.s)
		}
	}
}

fn main() {
	m := Sum({
		'a': 1
	})
	println(guard(m, true))
	println(guard(m, false))
	println(value(m, true))
	branches(m, true)
	branches(m, false)
	unassigned(m)
}
