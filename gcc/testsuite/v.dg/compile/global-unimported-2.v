// The globals visible in every module of a program are those of its
// modules: a global of a module that nothing imports is not one, as with
// the official V compiler.
// { dg-options "-fv-unscoped-globals" }
module main

fn main() {
	gm_value = 3 // { dg-error "undefined identifier 'gm_value'" }
	println(gm_value) // { dg-error "undefined identifier 'gm_value'" }
}
