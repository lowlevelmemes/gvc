// As with the official V compiler, a module that a file imports without
// using it is reported.
import strings // { dg-warning "module 'strings' is imported but never used" }
import math as _

fn main() {
	println(1)
}
