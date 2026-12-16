// A reference to a local fixed array may only be lent to a call.
const table = [1, 2, 3]!

struct S {
	arr [3]int
}

fn use_ptr(p voidptr) bool {
	return p != unsafe { nil }
}

fn param(b [3]int) {
	p := &b[1] // { dg-error "cannot reference fixed array .b. outside .unsafe. blocks" }
	_ = p
}

fn main() {
	a := [1, 2, 3]!
	s := S{}
	first := true
	p1 := &a[0] // { dg-error "cannot reference fixed array .a. outside .unsafe. blocks" }
	p2 := voidptr(&a) // { dg-error "cannot reference fixed array .a. outside .unsafe. blocks" }
	for x in &a { // { dg-error "cannot reference fixed array .a. outside .unsafe. blocks" }
		_ = x
	}
	// Accepted: lent to a call, unsafe code, static storage, fields.
	_ = use_ptr(&a[0])
	_ = use_ptr(voidptr(&a[1]))
	_ = use_ptr(if first { &a[0] } else { &a[2] })
	p3 := unsafe { &a[0] }
	p4 := &table[0]
	p5 := &s.arr[0]
	_ = p1
	_ = p2
	_ = p3
	_ = p4
	_ = p5
	param(a)
}
