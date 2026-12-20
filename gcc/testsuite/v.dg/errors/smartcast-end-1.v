// { dg-do compile }
// What ends a smart cast.

struct Pair {
mut:
	n int
}

type Sum = Pair | []string

struct World {
mut:
	s Sum
	x int
}

fn (mut w World) next() int {
	w.x++
	return w.x
}

fn swap(mut s Sum) {
	s = Sum(Pair{9})
}

fn main() {
	mut w := World{
		s: Pair{1}
	}
	if mut w.s is Pair {
		w.next()
		println(w.s.n) // { dg-error "type 'Sum' has no field 'n'" }
	}
	if mut w.s is Pair {
		swap(mut w.s)
		println(w.s.n) // { dg-error "type 'Sum' has no field 'n'" }
	}
	if mut w.s is Pair {
		for _ in 0 .. 2 {
			w.next()
		}
		println(w.s.n) // { dg-error "type 'Sum' has no field 'n'" }
	}
	if mut w.s is Pair {
		if w.next() > 0 {
			println(w.s.n)
		}
		println(w.s.n) // { dg-error "type 'Sum' has no field 'n'" }
	}
	if mut w.s is Pair {
		f := fn [mut w] () {
			w.x++
		}
		f()
		println(w.s.n) // { dg-error "type 'Sum' has no field 'n'" }
	}
	match mut w.s {
		Pair {
			w.s = Sum(['a'])
			println(w.s.n) // { dg-error "type 'Sum' has no field 'n'" }
		}
		else {}
	}
	if w.s !is Pair {
		return
	}
	w.next()
	println(w.s.n) // { dg-error "type 'Sum' has no field 'n'" }
}
