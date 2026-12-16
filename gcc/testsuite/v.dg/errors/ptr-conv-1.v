// References convert implicitly only as the official V compiler converts
// them: not to references to other types, also in unsafe code, but for
// those to integers, nor back to values when returned.
struct Sx {
	x int
}

struct Tx {
	y int
}

enum Kind {
	a
	b
}

fn deref(p &Sx) Sx {
	return p // { dg-error "cannot use '&Sx' as 'Sx' in return value" }
}

fn main() {
	s := &Sx{}
	mut t := &Tx{}
	unsafe {
		t = s // { dg-error "cannot use '&Sx' as '&Tx' in assignment" }
	}
	mut n := 0
	k := Kind.b
	unsafe {
		n = k // { dg-error "cannot use 'Kind' as 'int' in assignment" }
	}
	mut w := &u64(unsafe { nil })
	b := &u8(unsafe { nil })
	unsafe {
		w = b
	}
	mut q := s
	q = voidptr(t) // { dg-error "cannot use 'voidptr' as '&Sx' in assignment" }
	println('${voidptr(q)} ${voidptr(w)} ${n}')
	println(deref(s))
}
