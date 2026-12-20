// { dg-do compile }
// A function that takes a shared value, which refers to its lock too, is none
// that takes another one, a reference or a `mut` argument.

struct Pair {
mut:
	n int
}

fn fill(shared p Pair) {
	lock p {
		p.n++
	}
}

fn (shared p Pair) inc() {
	lock p {
		p.n++
	}
}

fn run(f fn (Pair)) {
	f(Pair{1})
}

fn run_mut(f fn (mut Pair)) {
	mut p := Pair{1}
	f(mut p)
}

fn run_ref(f fn (&Pair)) {
	p := Pair{1}
	f(&p)
}

fn run_shared(f fn (shared p Pair)) {
	println(isnil(f))
}

interface Filler {
	fill(shared p Pair) // { dg-error "a method of an interface cannot take a 'shared' argument" }
}

fn take(f Filler) {
	f.fill(Pair{1})
}

fn main() {
	run(fill) // { dg-error "cannot use 'fn .shared Pair.' as 'fn .Pair.' in argument" }
	run_mut(fill) // { dg-error "cannot use 'fn .shared Pair.' as 'fn .mut Pair.' in argument" }
	run_ref(fill) // { dg-error "cannot use 'fn .shared Pair.' as 'fn .Pair.' in argument" }
	run_shared(fill)
	run_shared(Pair.inc)
	f := Pair.inc
	f(Pair{1}) // { dg-error "cannot use 'Pair' as 'shared Pair' in argument" }
}
