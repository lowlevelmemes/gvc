// A module is the one of its directory, whatever path imports it: what
// identity_1.app.maker imports as figures, which is beside it, is the module
// identity_1.app.figures.  And two modules util, each beside the one that
// imports it, are two modules.
module main

import identity_1.app.figures
import identity_1.app.maker
import identity_1.one.user as first
import identity_1.two.user as second

fn main() {
	mut t := figures.Thing{
		n: 1
	}
	t = maker.make(4)
	println(t.twice())
	println(first.get())
	println(second.get())
}

// { dg-do compile }
