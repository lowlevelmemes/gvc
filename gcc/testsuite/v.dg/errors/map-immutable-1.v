// { dg-do compile }
// The values of an immutable map are immutable, as the official compiler has
// it: those of a parameter, a constant, a field, a loop variable, and of a map
// in another or in an array.

struct Va {
mut:
	n int
	a []int
}

fn (mut v Va) inc() {
	v.n++
}

struct Hold {
	im map[string]int
mut:
	m  map[string]int
	s  map[string]Va
	mm map[string]map[string]int
}

const cm = {
	'a': 1
}

fn set(mut v Va) {
	v.n = 2
}

fn writes(m map[string]Va, h Hold, r &Hold, p &map[string]int, l []map[string]int) {
	m['a'] = Va{} // { dg-error "cannot modify 'm.'a'.': the value is immutable" }
	m['a'].n = 1 // { dg-error "cannot modify" }
	m['a'].n++ // { dg-error "cannot modify" }
	m['a'].a << 1 // { dg-error "is immutable, declare it with 'mut' to append to it" }
	m['a'].inc() // { dg-error "the receiver of 'inc' is immutable" }
	set(mut m['a']) // { dg-error "is immutable, it cannot be passed as a 'mut' argument" }
	h.m['a'] += 2 // { dg-error "cannot modify" }
	h.mm['a']['b'] = 2 // { dg-error "cannot modify" }
	r.m['a'] = 3 // { dg-error "cannot modify" }
	r.s['a'].n = 3 // { dg-error "cannot modify" }
	p['a'] = 4 // { dg-error "cannot modify" }
	l[0]['a'] = 5 // { dg-error "cannot modify" }
	cm['a'] = 6 // { dg-error "cannot modify" }
}

fn field(mut h Hold) {
	h.im['a'] = 1 // { dg-error "immutable" }
	for _, v in h.mm {
		v['a'] = 1 // { dg-error "cannot modify" }
	}
	h.m['a'] = 1
	h.mm['a']['b'] = 1
	h.s['a'].n++
	h.s['a'].a << 1
	for _, mut v in h.mm {
		v['a'] = 1
	}
	unsafe {
		h.im['b'] = 1
	}
}

fn main() {
	mut h := Hold{}
	field(mut h)
	writes(h.s, h, &h, &h.m, [h.m])
}
