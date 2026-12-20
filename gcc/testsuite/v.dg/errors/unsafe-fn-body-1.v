// { dg-do compile }
// The body of an @[unsafe] function is checked where it is not in an unsafe
// block, as the official compiler checks it: not the calls of other @[unsafe]
// functions, nor the conversions of a voidptr, nor writes to what is immutable.

struct Aa {
mut:
	n int
}

struct Bb {
	m int
}

union Uu {
	a int
	b f64
}

@[unsafe]
fn danger(n int) int {
	return n
}

@[unsafe]
fn body(p &Aa, v voidptr, u Uu) {
	println(danger(1))
	f := danger
	println(f(2))
	q := malloc(5)
	free(q)
	println(p[1].n) // { dg-error "pointer indexing is only allowed in .unsafe. blocks" }
	println(u.a) // { dg-error "unsafe" }
	b := &Bb(p) // { dg-error "unsafe" }
	println(b.m)
	a := &Aa(v)
	println(a.n)
	x := Aa{1}
	x.n = 2
	y := [1]
	y << x.n
	println(y)
	r := &int(nil) // { dg-error "unsafe" }
	println(isnil(r))
	g := fn [p] () int {
		return p[2].n + danger(3) // { dg-error "pointer indexing is only allowed in .unsafe. blocks" }
	}
	println(g())
	unsafe {
		println(p[1].n)
		println(u.a)
	}
}

fn main() {
	x := Aa{1}
	unsafe { body(&x, voidptr(&x), Uu{
		a: 1
	}) }
}
