// With -fv-strictly-conforming, a variable of a file without a module
// clause, which is part of the module main, may have the name main, as with
// the official V compiler.
// { dg-options "-fv-strictly-conforming" }

fn main() {
	main := 4
	println(main)
}
