// A function returns no reference to the struct of a `mut` parameter by its
// name alone outside unsafe code, as with the official compiler.
// { dg-do compile }

struct Plain {
mut:
	n int
}

@[heap]
struct Heap {
mut:
	n int
}

fn (mut p Plain) itself() &Plain {
	return p // { dg-error "'p' cannot be referenced outside 'unsafe' blocks" }
}

fn argument(mut p Plain) &Plain {
	return (p) // { dg-error "'p' cannot be referenced outside 'unsafe' blocks" }
}

fn (mut p Plain) address() &Plain {
	return &p
}

fn (mut p Plain) in_unsafe() &Plain {
	return unsafe { p }
}

fn (mut h Heap) itself() &Heap {
	return h
}

fn generic[T](mut x T) &T {
	return x
}

fn main() {
	mut p := Plain{1}
	mut h := Heap{2}
	println(p.itself().n + argument(mut p).n + p.address().n + p.in_unsafe().n + h.itself().n +
		generic(mut p).n)
}
