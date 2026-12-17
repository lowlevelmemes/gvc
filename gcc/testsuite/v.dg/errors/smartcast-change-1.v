// A smart cast, or the narrowing of an option, holds until what it is in
// may be replaced: by a mutable method of what holds it, or by passing
// that, or the value itself as a whole, as a mutable argument.
module main

interface Thing {}

struct Aa {
	p &int
}

struct Bb {
	n u64
}

type Sum = Aa | Bb

struct Holder {
mut:
	t   Thing
	s   Sum
	opt ?Aa
}

fn (mut h Holder) swap() {
	h.t = Bb{1}
	h.s = Bb{1}
	h.opt = none
}

fn (h Holder) read() int {
	return 1
}

fn swap_fn(mut h Holder) {
	h.swap()
}

fn swap_t(mut t Thing) {
	t = Bb{1}
}

fn main() {
	x := 7
	mut h := Holder{
		t:   Aa{&x}
		s:   Aa{&x}
		opt: Aa{&x}
	}
	if mut h.t is Aa {
		h.read()
		println(*h.t.p)
		h.swap()
		println(*h.t.p) // { dg-error "type 'Thing' has no field 'p'" }
	}
	if mut h.s is Aa {
		swap_fn(mut h)
		println(*h.s.p) // { dg-error "type 'Sum' has no field 'p'" }
	}
	if mut h.t is Aa {
		swap_t(mut h.t)
		println(*h.t.p) // { dg-error "type 'Thing' has no field 'p'" }
	}
	if h.opt != none {
		println(*h.opt.p)
		h.swap()
		println(*h.opt.p) // { dg-error "type '\\?Aa' has no field 'p'" }
	}
}
