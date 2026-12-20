// { dg-do run }
// { dg-output-file "sort-mut-1.out" }
// What compares the elements of a mutable array, or of a copy, may change
// them.

struct Thing {
mut:
	n    int
	seen int
}

fn main() {
	mut a := [Thing{3, 0}, Thing{1, 0}, Thing{2, 0}]
	a.sort_with_compare(fn (mut x Thing, mut y Thing) int {
		x.seen = 1
		y.seen = 1
		return x.n - y.n
	})
	println(a.map(it.n))
	println(a.all(it.seen == 1))
	b := a.sorted_with_compare(fn (mut x Thing, mut y Thing) int {
		return y.n - x.n
	})
	println(b.map(it.n))
	println(a.map(it.n))
}
