// { dg-do compile }
// An immutable reference is no `mut` argument, also of the method of an
// interface, and a parameter that refers to a struct is not given to a variable
// or a field, as the official compiler has it.

struct Va {
mut:
	n int
}

@[heap]
struct Hp {
mut:
	n int
}

struct Hr {
	v &Va
}

struct Hh {
	v &Hp
}

// As a @[heap] struct may.
@[heap]
struct Hk {
	v &Va
}

interface Setter {
	set(mut v Va)
}

struct Sa {}

fn (s Sa) set(mut v Va) {
	v.n = 1
}

fn change(mut v Va) {
	v.n = 9
}

fn args(v &Va, l []&Va, s Setter, w Va) {
	change(mut v) // { dg-error "'v' is immutable, it cannot be passed as a 'mut' argument" }
	for x in l {
		change(mut x) // { dg-error "'x' is immutable, it cannot be passed as a 'mut' argument" }
	}
	s.set(mut v) // { dg-error "'v' is immutable, it cannot be passed as a 'mut' argument" }
	s.set(mut w) // { dg-error "'w' is immutable, it cannot be passed as a 'mut' argument" }
}

fn given(v &Va, h &Hp) {
	mut y := v // { dg-error "'v' cannot be assigned outside 'unsafe' blocks" }
	y.n = 5 // { dg-error "'y.n' aliases mutable data from an immutable value" }
	z := Hr{v} // { dg-error "'v' cannot be assigned outside 'unsafe' blocks" }
	println(z.v.n)
	a := unsafe { v }
	b := Hh{h}
	k := &Hk{v}
	println(a.n + b.v.n + k.v.n)
	f := fn [v] () {
		c := v // { dg-error "'v' cannot be assigned outside 'unsafe' blocks" }
		println(c.n)
	}
	f()
	g := fn (w &Va) {
		c := w
		println(c.n)
	}
	g(v)
}

fn (v &Va) keep() Hr {
	return Hr{v}
}

fn main() {
	mut v := Va{}
	mut r := &v
	change(mut r)
	change(mut v)
	s := Setter(Sa{})
	s.set(mut v)
	args(&v, [&v], s, v)
	given(&v, &Hp{})
	println(v.keep().v.n)
}
