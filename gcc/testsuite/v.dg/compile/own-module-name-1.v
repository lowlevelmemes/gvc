// A module names what it declares with its own name too, functions named after
// builtin types among them, as with the official compiler.
module main

import own_1.ownmod

fn main() {
	println(ownmod.get())
	println(ownmod.i64())
	println(ownmod.ownmod())
}

// { dg-do compile }
