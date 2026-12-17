// As V's documentation has it, the methods that change a flag enum value
// need a mutable receiver, but in unsafe code, which may change any flag
// value with storage; constants have none.
module main

@[flag]
enum Perm {
	read
	write
}

const pc = Perm.read

struct Holder {
	p Perm
}

fn main() {
	x := Perm.read
	x.set(.write) // { dg-error "flag enum method 'set' requires a mutable receiver" }
	pc.set(.write) // { dg-error "flag enum method 'set' requires a mutable receiver" }
	h := Holder{}
	h.p.clear(.read) // { dg-error "flag enum method 'clear' requires a mutable receiver" }
	Perm.read.toggle(.write) // { dg-error "flag enum method 'toggle' requires a mutable receiver" }
	unsafe { x.toggle(.write) }
	mut y := Perm.read
	y.set_all()
	y.clear_all()
}
