// With -fv-unscoped-globals, a global is visible in every module of a
// program, also in the modules that do not import the module that declares
// it, as with the official V compiler.
// { dg-options "-fv-unscoped-globals" }
module main

fn main() {
	gm_value = 3
	println(gm_value)
}
