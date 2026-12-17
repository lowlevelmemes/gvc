// Taking the bits of a struct for those of another, a value could become
// references: outside unsafe, a struct is not cast to another struct type,
// which the official V compiler deprecates.
module main

struct Num {
	x u64
}

struct Ref {
	p &int
}

type Alias = Num

fn main() {
	a := Num{0x1234}
	b := Ref(a) // { dg-error "cannot cast 'Num' to the struct 'Ref' outside 'unsafe'" }
	c := Alias(a)
	d := unsafe { Ref(a) }
	println('${voidptr(b.p)} ${c.x} ${voidptr(d.p)}')
}
