// As with the official compiler, `&Sum(p)` of a voidptr P, which reads P as
// a reference to a sum, is only allowed in unsafe code.
type Event = int | string

fn main() {
	x := 5
	p := voidptr(&x)
	_ = &Event(p) // { dg-error "outside 'unsafe'" }
}
