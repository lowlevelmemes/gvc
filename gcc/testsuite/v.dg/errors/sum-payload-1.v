// A reference to the payload of a mutable sum type would point to another
// variant once one is assigned to the sum: taking its address needs unsafe.
module main

struct Aa {
mut:
	x u64
}

struct Bb {
	s string
}

type Ss = Aa | Bb

fn main() {
	mut s := Ss(Aa{1})
	r := &(s as Aa) // { dg-error "cannot take the address of the payload of a mutable sum type outside 'unsafe'" }
	if mut s is Aa {
		q := &s.x // { dg-error "cannot take the address of the payload of a mutable sum type outside 'unsafe'" }
		s.x = 2
		println(q)
	}
	t := Ss(Aa{3})
	u := &(t as Aa)
	v := unsafe { &(s as Aa) }
	println('${r.x} ${u.x} ${v.x}')
}
