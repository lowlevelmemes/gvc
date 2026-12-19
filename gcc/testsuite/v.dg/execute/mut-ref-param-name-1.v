// typeof and dump name a `mut p &T` parameter as the reference that it
// is, `&T`, also in a closure that captures it, and a `mut v T` one as
// a reference to its value.
struct T {
mut:
	v int
}

fn plain(mut s &T, mut u T, mut n []int) {
	println(typeof(s).name)
	println(typeof(u).name)
	println(typeof(n).name)
	dump(s)
	dump(u)
	f := fn [mut s, mut u] () {
		println(typeof(s).name)
		println(typeof(u).name)
		dump(s)
		dump(u)
	}
	f()
}

fn main() {
	mut p := &T{1}
	mut q := T{2}
	mut n := [1]
	plain(mut p, mut q, mut n)
}

// { dg-output-file "mut-ref-param-name-1.out" }
