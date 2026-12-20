// As with the official compiler, a value is no argument for a parameter that is
// a private interface of another module; a reference to such an interface, and a
// `mut` one, take it.
// { dg-do compile }

import privif

struct Thing {
	n int
}

pub fn (t Thing) name() string {
	return 'thing'
}

fn main() {
	mut t := Thing{}
	println(privif.give(t)) // { dg-error "'Thing' cannot implement private interface 'privif.Sink' of other module" }
	println(privif.give_opt(&t)) // { dg-error "'&Thing' cannot implement private interface 'privif.Sink' of other module" }
	println(privif.give_ref(&t))
	println(privif.give_mut(mut t))
}
