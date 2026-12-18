// As with the official compiler, a char is printed only by its address or
// as an integer.
type MyChar = char

fn main() {
	c := char(65)
	m := MyChar(66)
	println('${c}') // { dg-error "type 'char' cannot be used in string interpolation" }
	println('${m}') // { dg-error "type 'char' cannot be used in string interpolation" }
	println(c) // { dg-error "'println' cannot print type 'char' directly" }
	eprint(c) // { dg-error "'eprint' cannot print type 'char' directly" }
	println(m)
	println(int(c))
}
