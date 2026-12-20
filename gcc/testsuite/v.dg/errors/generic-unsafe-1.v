// { dg-do compile }
// Safe generic functions need unsafe blocks as others do, which the official
// compiler does not check.

struct Va {
mut:
	n int
}

fn work[T](val &T, p &Va, v voidptr) {
	mut q := val
	*q = T(6) // { dg-error "modifying variables via dereferencing can only be done in 'unsafe' blocks" }
	println(p[0].n) // { dg-error "pointer indexing is only allowed in 'unsafe' blocks" }
	r := p + 1 // { dg-error "pointer arithmetic is only allowed in 'unsafe' blocks" }
	println(isnil(r))
	w := &T(v) // { dg-error "only allowed in 'unsafe' code" }
	println(*w)
	z := &Va(0) // { dg-error "cannot null cast a struct pointer" }
	println(isnil(z))
}

fn main() {
	x := 5
	work(&x, &Va{7}, &x)
}
