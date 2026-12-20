// { dg-do compile }
// What an interface holds is changed through a smart cast only where the
// interface may be changed and the cast says `mut`, as with the official
// compiler.

struct Sa {
mut:
	n int
}

fn (s Sa) val() int {
	return s.n
}

fn (mut s Sa) inc() {
	s.n++
}

fn change(mut s Sa) {
	s.n = 5
}

interface Aa {
	val() int
}

struct Holder {
mut:
	a Aa
}

fn param(x Aa) {
	if x is Sa {
		x.inc() // { dg-error "the receiver of 'inc' is immutable, but the method needs a mutable one" }
		x.n = 5 // { dg-error "immutable" }
		change(mut x) // { dg-error "'x' is immutable, it cannot be passed as a 'mut' argument" }
		println(x.n)
	}
}

fn mut_param(mut x Aa) {
	if x is Sa {
		x.inc() // { dg-error "the receiver of 'inc' is immutable, but the method needs a mutable one" }
	}
	if mut x is Sa {
		x.inc()
		x.n = 5
		change(mut x)
	}
	match mut x {
		Sa { x.inc() }
		else {}
	}
}

fn guard(mut x Aa) {
	if mut x !is Sa {
		return
	}
	x.inc()
}

fn main() {
	param(Sa{1})
	mut v := Aa(Sa{1})
	mut_param(mut v)
	guard(mut v)
	l := [Aa(Sa{1})]
	for x in l {
		if x is Sa {
			x.inc() // { dg-error "the receiver of 'inc' is immutable, but the method needs a mutable one" }
		}
	}
	mut h := Holder{Sa{1}}
	if mut h.a is Sa {
		h.a.inc()
	}
	// Only `x is T` of a variable needs it.
	if h.a is Sa {
		h.a.inc()
		h.a.n = 5
		change(mut h.a)
	}
	match v {
		Sa { v.inc() }
		else {}
	}
	mut m := [Aa(Sa{1})]
	if m[0] is Sa {
		m[0].inc()
	}
	k := Holder{Sa{1}}
	if mut k.a is Sa {
		k.a.n++ // { dg-error "immutable" }
	}
}
