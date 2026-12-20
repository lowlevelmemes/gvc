// { dg-do run }
// { dg-output-file "smartcast-end-1.out" }
// A smart cast ends after a statement of its own block that gives what holds
// the value to a `mut` parameter or receiver.  It goes on in the statement
// itself, in the branches of a match, and after the blocks inside its own,
// where each read checks what the place holds.

struct Pair {
mut:
	n int
	s string
}

fn (p &Pair) show() {
	println('${p.n} ${p.s}')
}

struct List {
mut:
	items []Pair
	m     map[int]Pair
}

type Sum = List | Pair | []string

struct World {
mut:
	s Sum
	x int
}

fn (mut w World) next() int {
	w.x++
	return w.x
}

fn next(mut w World) int {
	return w.next()
}

fn (mut w World) replace() int {
	w.s = List{}
	return w.next()
}

fn swap(mut s Sum) {
	s = Sum(Pair{9, 'nine'})
}

fn check(name string, f fn ()) {
	defer {
		if msg := recover() {
			println('${name}: ${msg}')
		}
	}
	f()
}

fn new_world() World {
	return World{
		s: Pair{1, 'one'}
	}
}

fn main() {
	mut w := new_world()
	if mut w.s is Pair {
		w.s.n = next(mut w)
	}
	if mut w.s is Pair {
		w.s.n += next(mut w)
	}
	if mut w.s is Pair {
		w.s.n, w.s.s = w.next(), 'two'
	}
	println(w.s)
	if mut w.s is Pair {
		println(next(mut w) + w.s.n)
	}
	match mut w.s {
		Pair {
			next(mut w)
			w.s.show()
			swap(mut w.s)
			w.s.n = w.next()
			w.s.show()
		}
		else {}
	}
	if mut w.s is Pair {
		if w.x > 0 {
			w.next()
			w.s.show()
		}
		w.s.show()
		for _ in 0 .. 2 {
			w.next()
			w.s.show()
		}
	}
	w.s = List{
		items: [Pair{4, 'four'}, Pair{5, 'five'}]
	}
	w.x = 0
	if mut w.s is List {
		w.s.items[next(mut w)] = Pair{w.next(), 'x'}
	}
	if mut w.s is List {
		w.s.m[w.next()] = Pair{w.next(), 'y'}
	}
	println(w.s)
	w.s = ['a', 'b']
	if mut w.s is []string {
		w.s[0] = w.next().str()
	}
	println(w.s)
	check('match', fn () {
		mut w := new_world()
		match mut w.s {
			Pair {
				w.replace()
				w.s.show()
			}
			else {}
		}
	})
	check('inner block', fn () {
		mut w := new_world()
		if mut w.s is Pair {
			if w.x == 0 {
				w.replace()
			}
			w.s.show()
		}
	})
	check('inner assignment', fn () {
		mut w := new_world()
		if mut w.s is Pair {
			if w.x == 0 {
				w.s = Sum(['a'])
			}
			w.s.show()
		}
	})
	check('same statement', fn () {
		mut w := new_world()
		if mut w.s is Pair {
			println(w.replace() + w.s.n)
		}
	})
	check('assignment', fn () {
		mut w := new_world()
		if mut w.s is Pair {
			w.s.n = w.replace()
		}
	})
}
