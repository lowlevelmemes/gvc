// Atomic values are numbers, bools, enums, pointers and functions of at
// most 8 bytes; a capture with `shared` is of a shared variable, which is
// captured with it, not with `mut` nor plain.
module main

struct Sh {
mut:
	n int
}

struct S {
mut:
	s atomic string // { dg-error "an atomic value is a number" }
	t atomic int
}

fn main() {
	atomic x := 'text' // { dg-error "an atomic value is a number" }
	mut y := 1
	shared z := Sh{}
	f := fn [shared y] () { // { dg-error "'y' is not a shared variable" }
	}
	g := fn [mut z] () { // { dg-error "shared variable 'z' is captured" }
	}
	h := fn [z] () { // { dg-error "shared variable 'z' is captured" }
	}
	_ = x
	_ = f
	_ = g
	_ = h
	_ = S{}
	y++
}
