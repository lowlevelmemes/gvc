// { dg-do run }
// The option that a `mut a ?T` parameter is, is a ?&T that refers to the value
// of the caller, which lives on the heap where that is kept.
struct Point {
mut:
	x int
}

struct Store {
mut:
	r ?&Point
}

fn ret(mut a ?Point) ?&Point {
	return a
}

fn put(mut s Store, mut a ?Point) {
	s.r = a
}

fn make() ?&Point {
	mut p := Point{4}
	return ret(mut p)
}

fn clobber(n int) int {
	mut a := [64]int{}
	for i in 0 .. 64 {
		a[i] = n + i
	}
	return a[n % 64]
}

fn main() {
	r := make() or { &Point{} }
	println(clobber(3))
	println(r.x)
	mut p := Point{1}
	mut s := Store{}
	put(mut s, mut p)
	p.x = 9
	if v := s.r {
		println(v.x)
	}
	mut n := ?Point(none)
	println(ret(mut n) == none)
}

// { dg-output-file "mut-option-ref-1.out" }
