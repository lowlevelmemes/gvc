// Each read through a smart cast, or a narrowed option, checks that the
// value still is what the cast relies on, and panics if it was replaced
// in ways that the compiler cannot follow: through another reference, or
// later in a loop.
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
	sum Sum
	t   Thing
	opt ?Aa
}

fn (mut h Holder) reset() {
	h.sum = Bb{1}
	h.t = Bb{1}
	h.opt = none
}

fn through_reference() {
	defer {
		if msg := recover() {
			println(msg)
		}
	}
	x := 7
	mut h := Holder{
		sum: Aa{&x}
		t:   Aa{&x}
		opt: Aa{&x}
	}
	mut r := &h
	if mut h.sum is Aa {
		println(*h.sum.p)
		r.reset()
		println(*h.sum.p)
	}
}

fn in_loop() {
	defer {
		if msg := recover() {
			println(msg)
		}
	}
	x := 8
	mut h := Holder{
		sum: Aa{&x}
		t:   Aa{&x}
		opt: Aa{&x}
	}
	if mut h.t is Aa {
		for _ in 0 .. 2 {
			println(*h.t.p)
			h.reset()
		}
	}
}

fn narrowed() {
	defer {
		if msg := recover() {
			println(msg)
		}
	}
	x := 9
	mut h := Holder{
		sum: Aa{&x}
		t:   Aa{&x}
		opt: Aa{&x}
	}
	mut r := &h
	if h.opt != none {
		println(*h.opt.p)
		r.reset()
		println(*h.opt.p)
	}
}

fn main() {
	through_reference()
	in_loop()
	narrowed()
	x := 10
	mut h := Holder{
		sum: Aa{&x}
		t:   Aa{&x}
		opt: Aa{&x}
	}
	if mut h.sum is Aa {
		h.sum = Aa{&x}
		println(*h.sum.p)
	}
}

// { dg-do run }
// { dg-output-file "smartcast-recheck-1.out" }
