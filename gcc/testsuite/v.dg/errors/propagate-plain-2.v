// { dg-do compile }
// What `!' after a value that cannot fail gets: a warning, or an error after
// the call of a function.

fn plain() int {
	return 4
}

fn main() {
	x := u8(7)
	y := int(x)! // { dg-warning "'!' has no effect on a value of type 'int'" }
	z := int(x)? // { dg-warning "'\\?' has no effect on a value of type 'int'" }
	println(y + z)
	println(plain()!) // { dg-error "'!' used on an expression of type 'int'" }
}
