// { dg-do compile }
// An argument is `mut` only where the parameter is, as with the official
// compiler.

struct Pair {
mut:
	n int
}

fn value(p Pair, m int) {}

fn refer(p &Pair) {}

fn (p Pair) meth(q Pair) {}

fn gen[T](p T) {}

fn many(a ...Pair) {}

fn change(mut p Pair) {}

fn main() {
	mut x := Pair{1}
	value(mut x, 5) // { dg-error "parameter 'p' of 'value' is not 'mut', so 'mut' is not needed" }
	refer(mut x) // { dg-error "parameter 'p' of 'refer' is not 'mut', so 'mut' is not needed" }
	x.meth(mut x) // { dg-error "parameter 'q' of 'meth' is not 'mut', so 'mut' is not needed" }
	gen(mut x) // { dg-error "parameter 'p' of 'gen' is not 'mut', so 'mut' is not needed" }
	f := value
	f(mut x, 5) // { dg-error "parameter '1' of 'function value' is not 'mut', so 'mut' is not needed" }
	change(mut x)
}
