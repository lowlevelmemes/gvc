// A field that all variants of a sum have is in what the sum holds: it stays a
// value of its type while a call, a loop, an interface or a thread uses it,
// though another variant, which has it elsewhere, replaces that meanwhile.
// { dg-do run }
// { dg-output-file "common-field-1.out" }

struct Part {
mut:
	t string
}

struct Aa {
mut:
	s string
	a []int
	k Part
}

struct Bb {
mut:
	x [8]u64
	s string
	a []int
	k Part
}

type Either = Aa | Bb

interface Titled {
mut:
	t string
}

@[heap]
struct Holder {
mut:
	e Either
}

fn (mut h Holder) turn() string {
	h.e = Bb{
		x: [8]u64{init: 0x4141414141}
		s: 'new'
		a: [7]
		k: Part{'part'}
	}
	return 'zz'
}

fn holder() &Holder {
	return &Holder{
		e: Aa{'abc', [1, 2], Part{'old'}}
	}
}

fn add(mut a []int, mut h Holder) {
	h.turn()
	a << 5
	println(a)
}

fn change(mut k Part, mut h Holder) {
	h.turn()
	k.t += '!'
	println(k.t)
}

fn (mut k Part) own(mut h Holder) {
	h.turn()
	k.t += '?'
	println(k.t)
}

fn (k &Part) show(mut h Holder) {
	h.turn()
	println(k.t)
}

fn (mut a Aa) both(mut h Holder) {
	h.turn()
	a.s += '+'
	println(a.s)
}

fn (mut b Bb) both(mut h Holder) {
	b.s += '-'
	println(b.s)
}

fn main() {
	mut h := holder()
	add(mut h.e.a, mut h)
	println(h.e.a)
	h = holder()
	change(mut h.e.k, mut h)
	println(h.e.k.t)
	h = holder()
	h.e.k.own(mut h)
	h = holder()
	h.e.k.show(mut h)
	h = holder()
	for x in h.e.a {
		h.turn()
		println(x)
	}
	h = holder()
	mut i := Titled(h.e.k)
	h.turn()
	i.t += 'i'
	println('${i.t} ${h.e.k.t}')
	h = holder()
	h.e.k.t += h.turn()
	println(h.e.k.t.len > 0)
	h = holder()
	match mut h.e {
		Aa, Bb { h.e.both(mut h) }
	}
	println(h.e.s)
	// Without a change meanwhile, the field itself is changed.
	h = holder()
	h.e.a << 3
	h.e.s += 'd'
	h.e.k.t = 'p'
	for mut x in h.e.a {
		x *= 2
	}
	println('${h.e.a} ${h.e.s} ${h.e.k.t}')
}
