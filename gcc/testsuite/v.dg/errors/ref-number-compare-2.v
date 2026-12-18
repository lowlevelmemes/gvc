// As with the official compiler, a reference to a number is compared with
// a number other than 0 only in unsafe code.
type AliasInt = int

fn main() {
	v := 5
	p := &v
	println(p == 5) // { dg-error "cannot use 'int literal' as '&int' outside 'unsafe' code" }
	a := AliasInt(5)
	q := &a
	println(q == AliasInt(5)) // { dg-error "cannot use 'AliasInt' as '&AliasInt' outside 'unsafe' code" }
	z := 0
	println(p == z) // { dg-error "cannot use 'int' as '&int' outside 'unsafe' code" }
	println(p == 0)
}
