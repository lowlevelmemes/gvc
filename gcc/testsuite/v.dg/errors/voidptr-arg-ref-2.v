// A voidptr takes no literal and no other value without storage of its
// own, as with the official compiler, and a struct by its address only
// with a warning; C functions take no value by its address.
module main

struct Msg {
	n int
}

fn take(p voidptr) {}

fn num() int {
	return 3
}

fn C.memcmp(a voidptr, b voidptr, n uint) int

fn main() {
	take(5) // { dg-error "cannot use" }
	take('lit') // { dg-error "cannot use" }
	take(num()) // { dg-error "cannot use" }
	take(Msg{}) // { dg-error "cannot use" }
	m := Msg{}
	take(m) // { dg-warning "automatic .Msg. referencing into .voidptr. is deprecated" }
	x := 1
	_ = unsafe { C.memcmp(x, x, 8) } // { dg-error "cannot use" }
}
