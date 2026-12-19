// With -fv-issue-compatible, a variable of a file without a module
// clause, which is part of the module main, may have the name main, as with
// the official V compiler.
// { dg-options "-fv-issue-compatible" }

fn main() {
	main := 4 // { dg-warning "declaration of 'main' shadows a function" }
	println(main)
}
