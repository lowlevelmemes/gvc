// As V's documentation has it for the top level project folder, a file of
// the program's own directory may declare a module of its own, which the
// program imports by its name: projmod1 is declared by projmod1.v.
module main

import projmod1

fn main() {
	println(projmod1.answer())
}

// { dg-do compile }
