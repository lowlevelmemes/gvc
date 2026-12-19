// A struct that a `mut` parameter refers to outlives the call that keeps a
// reference to it.
// { dg-do run }
// { dg-output-file "mut-kept-ref-1.out" }

struct Registry {
mut:
	last  &Leaky = unsafe { nil }
	opt   ?&Leaky
	all   []&Leaky
	named map[string]&Leaky
	raw   voidptr
	num   u64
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

fn (mut l Leaky) field() {
	l.reg.last = l
}

fn (mut l Leaky) option() {
	l.reg.opt = l
}

fn (mut l Leaky) push() {
	l.reg.all << l
}

fn (mut l Leaky) mapped() {
	l.reg.named['a'] = l
}

fn (mut l Leaky) raw() {
	l.reg.raw = voidptr(l)
}

fn (mut l Leaky) num() {
	l.reg.num = u64(l)
}

fn (mut l Leaky) result() !&Leaky {
	return l
}

fn (mut l Leaky) lit() Holder {
	return Holder{
		r: l
	}
}

fn (mut l Leaky) list() []&Leaky {
	return [l]
}

fn store(mut reg Registry, mut l Leaky) {
	reg.last = l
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
fn run(kind int, mut reg Registry) &Leaky {
	mut l := Leaky{
		n:   100 + kind
		reg: reg
	}
	match kind {
		0 { l.field() }
		1 { l.option() }
		2 { l.push() }
		3 { l.mapped() }
		4 { l.raw() }
		5 { l.num() }
		7 { return l.result() or { panic(err) } }
		8 { return l.lit().r }
		9 { return l.list()[0] }
		else { store(mut reg, mut l) }
	}
	return match kind {
		1 { reg.opt or { panic('none') } }
		2 { reg.all.last() }
		3 { reg.named['a'] or { panic('none') } }
		4 { unsafe { &Leaky(reg.raw) } }
		5 { unsafe { &Leaky(voidptr(reg.num)) } }
		else { reg.last }
	}
}

fn main() {
	for k in 0 .. 12 {
		mut reg := &Registry{}
		p := run(k, mut reg)
		overwrite(7)
		println('${k} ${p.n}')
	}
}
