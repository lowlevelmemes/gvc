// { dg-do run }
// { dg-output-file "return-order-1.out" }
// The values that a return, a branch or an array literal lists are read in
// order: a later one may replace the sum that an earlier one is in.

struct Pair {
	n int
	s string
}

struct Nums {
	a int
	b int
	c int
}

type Sum = Nums | Pair | []string

struct World {
mut:
	s Sum
	o ?Pair
	a []Pair
	n int
}

fn (mut w World) change() int {
	w.s = Nums{0x111111, 0x222222, 0x333333}
	w.o = none
	w.a = [Pair{9, 'nine'}]
	w.n++
	return w.n
}

fn (mut w World) pair() Pair {
	w.change()
	return Pair{7, 'seven'}
}

fn both(mut w World) (Pair, Pair) {
	if mut w.s is Pair {
		return w.s, w.pair()
	}
	return Pair{}, Pair{}
}

fn result(mut w World) !(Pair, int) {
	if mut w.s is Pair {
		return w.s, w.change()
	}
	return error('no pair')
}

fn option(mut w World) ?(Pair, int) {
	if w.o != none {
		return w.o, w.change()
	}
	return none
}

fn converted(mut w World) (Pair, int) {
	return w.s as Pair, w.change()
}

fn strings(mut w World) ([]string, string, int) {
	if mut w.s is []string {
		return w.s, w.s[1], w.change()
	}
	return [], '', 0
}

fn number(mut w World) (int, int, int) {
	return w.n, w.change(), w.n
}

fn world() World {
	return World{
		s: Pair{1, 'one'}
		o: Pair{2, 'two'}
		a: [Pair{3, 'three'}]
	}
}

fn main() {
	mut w := world()
	a, b := both(mut w)
	println('${a.n} ${a.s} ${b.n} ${b.s}')
	w = world()
	c, d := result(mut w)!
	println('${c.n} ${c.s} ${d}')
	w = world()
	e, f := option(mut w)?
	println('${e.n} ${e.s} ${f}')
	w = world()
	g, h := converted(mut w)
	println('${g.n} ${g.s} ${h}')
	w = world()
	w.s = ['a', 'b']
	i, j, k := strings(mut w)
	println('${i} ${j} ${k}')
	w = world()
	l, m, n := number(mut w)
	println('${l} ${m} ${n}')
	w = world()
	if mut w.s is Pair {
		o := [w.s, w.pair()]
		println('${o[0].n} ${o[0].s} ${o[1].n} ${o[1].s}')
	}
	w = world()
	if mut w.s is Pair {
		p := [w.s, w.pair()]!
		println('${p[0].n} ${p[0].s} ${p[1].n} ${p[1].s}')
	}
	w = world()
	q := [w.n, w.change(), w.n]
	println(q)
	w = world()
	r, t := if w.n == 0 { w.a[0], w.change() } else { Pair{}, 0 }
	println('${r.n} ${r.s} ${t}')
}
