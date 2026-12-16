// As with the official V compiler, a negative literal does not index an
// array, a string or a pointer.
fn main() {
	a := [1, 2, 3]
	s := 'abc'
	p := &a[1]
	println(a[-1]) // { dg-error "negative index '-1'" }
	println(s[-1]) // { dg-error "negative index '-1'" }
	println(unsafe { p[-1] }) // { dg-error "negative index '-1'" }
	println(a#[-1..])
	m := {
		-1: 'minus one'
	}
	println(m[-1])
}
