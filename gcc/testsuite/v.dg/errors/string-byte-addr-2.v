// A byte that `&s[i]` gives the address of cannot be changed through it
// outside unsafe, as strings are immutable.
fn main() {
	text := 'abc'
	p := &text[1]
	*p = 66 // { dg-error "dereferencing can only be done in" }
	text[0] = 65 // { dg-error "strings are immutable" }
}
