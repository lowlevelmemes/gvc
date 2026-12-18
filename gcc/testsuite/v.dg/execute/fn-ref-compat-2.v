// See fn-ref-compat-1.v: in unsafe code, a function whose parameter is a
// reference or `mut` is called through a function type of a voidptr.
module main

struct Aa {
mut:
	x int
}

type Handler = fn (voidptr)

fn on_a(a &Aa) {
	println(a.x)
}

fn on_mut(mut a Aa) {
	a.x++
}

fn call(h Handler, p voidptr) {
	h(p)
}

fn main() {
	mut a := Aa{1}
	call(unsafe { on_a }, &a)
	call(unsafe { on_mut }, &a)
	println(a.x)
}

// { dg-do run }
// { dg-output "1(\r\n|\n|\r)2" }
