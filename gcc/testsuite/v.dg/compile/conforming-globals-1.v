// With -fv-strictly-conforming, a global is visible in every module of a
// program, also in the modules that do not import the module that declares
// it, which another module imports, as with the official V compiler.
// { dg-options "-fv-strictly-conforming" }
module main

import gmodb

fn main() {
	gmodb.ping()
	gm_value = 3
	println(gm_value)
}
