// { dg-do compile }
// An expression is a statement only where it does something.

struct Aa {
	n int
}

fn main() {
	a := Aa{5}
	b := [1, 2]
	a // { dg-error "'a' evaluated but not used" }
	a.n // { dg-error "expression evaluated but not used" }
	b[0] // { dg-error "expression evaluated but not used" }
	1 + 1 // { dg-error "expression evaluated but not used" }
	1 in b // { dg-error "expression evaluated but not used" }
	b.len
	// { dg-error "expression evaluated but not used" "" { target *-*-* } .-1 }
	println(b.len)
}
