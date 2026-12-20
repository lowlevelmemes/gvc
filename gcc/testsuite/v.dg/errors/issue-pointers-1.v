// { dg-do compile }
// { dg-options "-fv-issue-compatible" }
// The official compiler only warns about pointer arithmetic, but not in generic
// functions, where it checks nothing that needs unsafe code.

fn plain(p &int, q &int) {
	r := p + 1 // { dg-warning "pointer arithmetic is only allowed in 'unsafe' blocks" }
	println(isnil(r))
	println(p - q) // { dg-warning "pointer arithmetic is only allowed in 'unsafe' blocks" }
	n := 5
	s := &u8(n) // { dg-error "cannot cast a number to '&u8' outside 'unsafe'" }
	println(isnil(s))
}

fn generic[T](p &T) {
	r := p + 1
	println(isnil(r))
	println(p[0])
	mut q := p
	*q = T(6)
}

fn main() {
	x := 5
	plain(&x, &x)
	generic(&x)
}
