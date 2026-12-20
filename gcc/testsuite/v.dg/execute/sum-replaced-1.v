// What an operand of an expression replaces the payload of a sum with is seen
// before the payload is read or written.
// { dg-do run }
// { dg-output-file "sum-replaced-1.out" }

struct Nums {
	a int
	b int
	c int
	d int
}

struct List {
mut:
	x []int
}

type Sum = List | Nums

struct Hold {
mut:
	s Sum
}

fn (mut h Hold) change() int {
	h.s = Nums{0x1234, 0x1234, 0x1234, 0x1234}
	return 0
}

fn check(name string, f fn (mut Hold)) {
	defer {
		if msg := recover() {
			println('${name}: ${msg}')
		}
	}
	mut h := &Hold{
		s: List{[1, 2]}
	}
	f(mut h)
	println('${name}: no panic')
}

fn main() {
	check('push', fn (mut h Hold) {
		if mut h.s is List {
			h.s.x << h.change()
		}
	})
	check('index', fn (mut h Hold) {
		if mut h.s is List {
			println(h.s.x[h.change()])
		}
	})
	check('copy', fn (mut h Hold) {
		if mut h.s is List {
			r := h.s.x.clone()
			h.change()
			println(r.len)
		}
	})
}
