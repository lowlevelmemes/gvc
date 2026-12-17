// As V's documentation has it, reading a member of a union, or taking its
// address, needs unsafe; writing one does not.
module main

union Num {
mut:
	i u64
	f f64
}

fn main() {
	mut n := Num{
		i: 1
	}
	n.i = 2
	x := n.f // { dg-error "reading a union field \\(or its address\\) requires 'unsafe'" }
	p := &n.i // { dg-error "reading a union field \\(or its address\\) requires 'unsafe'" }
	y := unsafe { n.f }
	println('${x} ${voidptr(p)} ${y}')
}
