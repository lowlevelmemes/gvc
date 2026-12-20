// { dg-do compile }
// A closure captures with `mut` only what is mutable, as its copy shares the
// elements of an array or a map.

struct Va {
mut:
	n int
}

fn param(a []int, p &Va, mut q Va) {
	f := fn [mut a] () { // { dg-error "the original 'a' is immutable" }
		a[0] = 2
	}
	f()
	g := fn [mut p] () { // { dg-error "the original 'p' is immutable" }
		p.n = 2
	}
	g()
	h := fn [mut q] () {
		q.n = 2
	}
	h()
}

fn main() {
	n := 1
	f := fn [mut n] () { // { dg-error "the original 'n' is immutable" }
		n++
	}
	f()
	for i in 0 .. 2 {
		g := fn [mut i] () { // { dg-error "the original 'i' is immutable" }
			i = 4
		}
		g()
	}
	mut m := 1
	h := fn [mut m] () {
		k := fn [mut m] () {
			m++
		}
		k()
	}
	h()
	mut v := Va{}
	param([1], &v, mut v)
}
