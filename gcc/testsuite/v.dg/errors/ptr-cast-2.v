// Outside unsafe code, as V's documentation has "conversion to pointer from
// an incompatible type" need unsafe, a number does not become a pointer,
// nor a voidptr or a reference to another type a reference; as with the
// official V compiler, a voidptr is assigned to a reference to a struct
// as the value of an unsafe expression.
struct S {
	x int
}

fn f(vp voidptr) {
	a := &u8(vp) // { dg-error "cannot cast 'voidptr' to '&u8' outside 'unsafe'" }
	b := &S(vp) // { dg-error "cannot cast 'voidptr' to '&S' outside 'unsafe'" }
	c := unsafe { &u8(vp) }
	n := u64(16)
	d := &u64(n) // { dg-error "cannot cast a number to '&u64' outside 'unsafe'" }
	e := &S(n) // { dg-error "cannot cast 'u64' to a struct pointer outside 'unsafe'" }
	g := &S(nil) // { dg-error "'nil' is only allowed in 'unsafe' code" }
	h := &S(u64(vp) + 8) // { dg-error "cannot cast 'u64' to a struct pointer outside 'unsafe'" }
	i := &u64(c) // { dg-error "cannot cast '&u8' to '&u64' outside 'unsafe'" }
	j := &char(c)
	k := voidptr(n) // { dg-error "cannot cast a number to 'voidptr' outside 'unsafe'" }
	l := voidptr(0)
	mut r := &S(unsafe { nil })
	r = unsafe { vp }
	unsafe {
		r = vp // { dg-error "cannot use 'voidptr' as '&S' in assignment" }
	}
	mut q := &u8(unsafe { nil })
	q = vp // { dg-error "cannot use 'voidptr' as '&u8' in assignment" }
	println('${voidptr(a)} ${voidptr(b)} ${voidptr(c)} ${voidptr(d)} ${voidptr(e)} ${voidptr(g)} ${voidptr(h)} ${voidptr(i)} ${voidptr(j)} ${k} ${l} ${voidptr(r)} ${voidptr(q)}')
}

fn main() {
	f(unsafe { nil })
}
