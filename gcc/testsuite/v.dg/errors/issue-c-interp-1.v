// { dg-do compile }
// { dg-options "-fv-issue-compatible" }
// The official compiler finds no value in a constant of C in a string.

fn main() {
	x := 3
	println('${C.EOF} ${x}') // { dg-error "expression does not return a value" }
	println('${C.EOF + 1}') // { dg-error "expression does not return a value" }
	println('${int(C.EOF)}')
}
