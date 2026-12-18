// A function whose parameter is a reference, or `mut`, stands for one
// whose parameter is a voidptr, as with the official compiler, but reads
// that voidptr as a reference to its type, which is only allowed in unsafe
// code; references to different types do not stand for each other; and a
// cast to another signature needs unsafe, as with the official compiler.
module main

struct Aa {
mut:
	x int
}

struct Bb {
	y string
}

type Handler = fn (voidptr)

type HandlerB = fn (&Bb)

type Maker = fn () &Aa

fn on_a(a &Aa) {}

fn on_mut(mut a Aa) {}

fn on_any(p voidptr) {}

fn make_any() voidptr {
	return unsafe { nil }
}

fn takes(h Handler) {}

fn takes_b(h HandlerB) {}

fn takes_maker(m Maker) {}

fn main() {
	takes(on_any)
	takes(on_a) // { dg-error "reads a voidptr as a reference to a type" }
	takes(on_mut) // { dg-error "reads a voidptr as a reference to a type" }
	takes_b(on_a) // { dg-error "cannot use" }
	takes_b(on_any)
	takes_maker(make_any) // { dg-error "cannot use" }
	takes(unsafe { on_a })
	h1 := Handler(on_any)
	h2 := Handler(on_a) // { dg-error "casting a function value from one function signature" }
	h5 := HandlerB(on_any) // { dg-error "casting a function value from one function signature" }
	h7 := unsafe { Handler(on_a) }
	_ = h1
	_ = h2
	_ = h5
	_ = h7
}
