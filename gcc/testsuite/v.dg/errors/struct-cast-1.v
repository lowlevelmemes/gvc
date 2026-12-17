// As with the official V compiler, a struct is not cast to another struct
// type, nor is a pointer cast to a struct, also in unsafe code: taking the
// bits of a struct for those of another, a value could become references.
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
	b := Ref(a) // { dg-error "cannot convert struct 'Num' to struct 'Ref'" }
	c := Alias(a)
	d := unsafe { Ref(a) } // { dg-error "cannot convert struct 'Num' to struct 'Ref'" }
	p := &a
	e := unsafe { Num(p) } // { dg-error "cannot cast '&Num' to struct" }
	vp := voidptr(p)
	f := unsafe { Num(vp) } // { dg-error "cannot cast 'voidptr' to struct" }
	g := unsafe { *&Num(vp) }
	println('${voidptr(b.p)} ${c.x} ${voidptr(d.p)} ${e.x} ${f.x} ${g.x}')
}
