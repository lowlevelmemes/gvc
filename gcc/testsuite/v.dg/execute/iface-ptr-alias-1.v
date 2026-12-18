// An alias of a reference implements interfaces with its own methods and
// those of what it refers to, which they get, also through embedded
// structs, and a reference to a reference holds what it refers to.
struct Base {
	base int
}

fn (b &Base) base_value() int {
	return b.base
}

struct Rec {
	Base
mut:
	n int
}

fn (r Rec) num() int {
	return r.n
}

fn (mut r Rec) set(n int) {
	r.n = n
}

type RecPtr = &Rec

fn (r RecPtr) label() string {
	return 'alias ${r.n}'
}

type RecPtrPtr = &&Rec

interface Mixed {
	num() int
	base_value() int
	label() string
mut:
	set(n int)
}

interface Inherited {
	num() int
mut:
	set(n int)
}

fn main() {
	mut r := Rec{
		Base: Base{3}
		n:    42
	}
	mut m := Mixed(RecPtr(&r))
	println('${m.num()} ${m.base_value()} ${m.label()}')
	m.set(9)
	println('${r.n} ${m.label()}')
	p := &r
	mut i := Inherited(RecPtrPtr(&p))
	i.set(11)
	println('${r.n} ${i.num()}')
}

// { dg-do run }
// { dg-output-file "iface-ptr-alias-1.out" }
