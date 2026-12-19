// The same through locals, struct literals, channels and other functions.
// { dg-do run }
// { dg-output-file "mut-kept-ref-2.out" }

struct Registry {
mut:
	last &Leaky = unsafe { nil }
	all  []&Leaky
	h    Holder = Holder{ r: unsafe { nil } }
}

struct Holder {
mut:
	r &Leaky
}

struct Leaky {
mut:
	n   int
	reg &Registry
}

fn (mut l Leaky) cond(c bool) {
	l.reg.last = if c { &l } else { &l }
}

fn (mut l Leaky) via_local() {
	mut p := &Leaky(unsafe { nil })
	p = l
	l.reg.last = p
}

fn (mut l Leaky) holder() {
	l.reg.h = Holder{l}
}

fn (mut l Leaky) holder2() {
	h := Holder{
		r: l
	}
	l.reg.h = h
}

fn (mut l Leaky) send(ch chan &Leaky) {
	ch <- l
}

fn send_ref(ch chan &Leaky, l &Leaky) {
	ch <- l
}

fn (l Leaky) keep(mut reg Registry) {
	reg.last = &l
}

fn (mut l Leaky) insert() {
	l.reg.all.insert(0, l)
}

fn take(mut reg Registry, l &Leaky) {
	reg.last = l
}

fn (mut l Leaky) forward(mut reg Registry) {
	take(mut reg, l)
}

fn take_all(mut reg Registry, l []&Leaky) {
	reg.all = l
}

@[noinline]
fn overwrite(n int) int {
	mut a := [64]int{init: index * n}
	mut t := 0
	for x in a {
		t += x & 1
	}
	return t
}

@[noinline]
fn run(kind int, mut reg Registry, ch chan &Leaky) {
	mut l := Leaky{
		n:   100 + kind
		reg: reg
	}
	match kind {
		0 { l.cond(true) }
		1 { l.via_local() }
		2 { l.holder() }
		3 { l.holder2() }
		4 { l.send(ch) }
		5 { send_ref(ch, l) }
		6 { l.keep(mut reg) }
		7 { l.insert() }
		8 { l.forward(mut reg) }
		9 { take(mut reg, l) }
		10 { take_all(mut reg, [&l]) }
		else { reg.last = &l }
	}
}

fn main() {
	for k in 0 .. 12 {
		mut reg := &Registry{}
		ch := chan &Leaky{cap: 2}
		run(k, mut reg, ch)
		overwrite(7)
		p := match k {
			2, 3 { reg.h.r }
			4, 5 { <-ch }
			7, 10 { reg.all[0] }
			else { reg.last }
		}
		println('${k} ${p.n}')
	}
}
