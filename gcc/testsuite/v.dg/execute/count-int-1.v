// As with the official compiler, count() counts the elements for which an
// operation that gives an integer, as `it % 2`, is not zero, and an
// integer plus a reference is pointer arithmetic, as a reference plus an
// integer is.
fn main() {
	a := [1, 2, 3, 4, 5]
	println(a.count(it % 2))
	println(a.count(it & 6))
	println(a.count(it > 2))
	items := [u64(10), 20, 30]
	p := unsafe { 1 + &items[1] }
	println(unsafe { *p })
	q := unsafe { &items[0] + 2 }
	println(unsafe { *q })
}

// { dg-output-file "count-int-1.out" }
