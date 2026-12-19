// As with the official compiler, only a parameter that refers to a fixed array
// is indexed as the array: indexes of other references to one are those of
// pointers, for unsafe code.
type Three = [3]u8

struct Holder {
	p &[3]u8
	q &Three
}

__global g = &[3]int{init: 6}

fn param(p &[3]u8, q &Three) u8 {
	return p[1] + q[2]
}

fn copied(p &[3]u8) u8 {
	q := p
	return q[1] // { dg-error "pointer indexing is only allowed in 'unsafe' blocks" }
}

fn main() {
	p := &[3]int{init: 4}
	println(p[1]) // { dg-error "pointer indexing is only allowed in 'unsafe' blocks" }
	println((*p)[1])
	println(g[0]) // { dg-error "pointer indexing is only allowed in 'unsafe' blocks" }
	a := [u8(1), 2, 3]!
	h := unsafe { Holder{&a, &a} }
	println(h.p[1]) // { dg-error "pointer indexing is only allowed in 'unsafe' blocks" }
	println(h.q[1]) // { dg-error "pointer indexing is only allowed in 'unsafe' blocks" }
	println(unsafe { h.p[1] + h.q[1] })
	println(param(h.p, h.q))
	println(copied(h.p))
}
