// Locals that are passed by reference to callees that do not keep the
// reference stay on the stack, which @[before_vinit] code checks, since it
// cannot allocate: so do references that callees keep, which pass their
// value, and locals that conversions, by-value parameters and receivers
// copy.
module main

struct My {
mut:
	n int
}

type Bytes = []u8

__global (
	kept = &My(unsafe { nil })
)

@[before_vinit]
fn (mut a My) inc() {
	a.n++
}

@[before_vinit]
fn (a &My) get() int {
	return a.n
}

@[before_vinit]
fn (a My) copy() My {
	return a
}

@[before_vinit]
fn bump(mut a My) int {
	a.inc()
	return a.get()
}

@[before_vinit]
fn read(a &My) int {
	return a.n
}

@[before_vinit]
fn copy_out(mut a My) My {
	b := a
	return b
}

@[before_vinit]
fn keep(p &My) {
	kept = p
}

@[before_vinit]
fn (mut b Bytes) first() u8 {
	return []u8(b)[0]
}

@[before_vinit]
fn early(p &My, mut bytes Bytes) int {
	mut m := My{1}
	m.inc()
	x := bump(mut m)
	y := read(m)
	z := copy_out(mut m)
	w := m.copy()
	q := unsafe { p }
	keep(q)
	return x + y + z.n + w.n + m.get() + bytes.first()
}

fn main() {
	mut b := Bytes([u8(1)])
	println(early(&My{5}, mut b))
}
