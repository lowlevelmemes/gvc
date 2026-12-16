// As with the official V compiler, outside unsafe code a null reference is
// written unsafe { nil }; nil and 0 are compared with references, and
// passed to C functions.
struct S {
	x int
}

struct H {
	r &S
}

fn C.c_take(p &S)

fn take(p &S) {
	println(voidptr(p))
}

fn ret_zero() &S {
	return 0 // { dg-error "cannot use '0' as '&S' outside 'unsafe'" }
}

fn ret_nil() &S {
	return nil // { dg-error "'nil' is only allowed in 'unsafe' code" }
}

fn ret_ok() &S {
	return unsafe { 0 }
}

fn main() {
	mut p := ret_ok()
	p = 0 // { dg-error "cannot use '0' as '&S' outside 'unsafe'" }
	take(0) // { dg-error "literal argument cannot be passed as reference parameter '&S'" }
	C.c_take(nil)
	C.c_take(0)
	h := H{
		r: 0 // { dg-error "assigning '0' to a reference field is only allowed in 'unsafe' blocks" }
	}
	if p == nil || p == 0 {
		println('null')
	}
	q := &S(0) // { dg-error "cannot null cast a struct pointer" }
	println('${voidptr(h.r)} ${voidptr(q)} ${voidptr(ret_zero())} ${voidptr(ret_nil())}')
}
