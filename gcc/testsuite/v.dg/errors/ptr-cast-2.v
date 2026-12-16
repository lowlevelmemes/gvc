// As with the official V compiler, outside unsafe code a number does not
// become a reference, and a voidptr becomes a reference to anything but a
// struct or an interface only with a warning; a voidptr is assigned to a
// reference to a struct as the value of an unsafe expression.
struct S {
	x int
}

fn f(vp voidptr) {
	a := &u8(vp) // { dg-warning "casting voidptr to '&u8' is only allowed in 'unsafe' code" }
	b := &S(vp)
	c := unsafe { &u8(vp) }
	n := u64(16)
	d := &u64(n) // { dg-error "cannot cast a number to '&u64' outside 'unsafe'" }
	e := &S(n) // { dg-error "cannot cast 'u64' to a struct pointer outside 'unsafe'" }
	g := &S(nil) // { dg-error "'nil' is only allowed in 'unsafe' code" }
	h := &S(u64(vp) + 8)
	mut r := &S(unsafe { nil })
	r = unsafe { vp }
	unsafe {
		r = vp // { dg-error "cannot use 'voidptr' as '&S' in assignment" }
	}
	println('${voidptr(a)} ${voidptr(b)} ${voidptr(c)} ${voidptr(d)} ${voidptr(e)} ${voidptr(g)} ${voidptr(h)} ${voidptr(r)}')
}

fn main() {
	f(unsafe { nil })
}
