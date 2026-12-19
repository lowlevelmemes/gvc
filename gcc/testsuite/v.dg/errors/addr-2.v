// { dg-do compile }
// __addr(x) needs unsafe code.

fn main() {
	a := 4
	b := __addr(a) // { dg-error "only allowed in" }
	println(*b)
}
