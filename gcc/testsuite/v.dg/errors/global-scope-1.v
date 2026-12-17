// A global is visible by its name alone in its module only, and in the
// modules that import its module by its qualified name, where it is public,
// as any other symbol of a module is.
module main

import gscope

fn main() {
	gscope.bump()
	gscope.gpub = 2
	println(gscope.gpub)
	println(gscope.gpriv) // { dg-error "global 'gscope.gpriv' is private" }
	println(gpub) // { dg-error "undefined identifier 'gpub'" }
	gpriv := 3
	println(gpriv)
}
