// As V's documentation has it, the fields of an array are read-only: only
// unsafe code modifies them.
module main

fn shrink(mut a []int) {
	a.len = 1 // { dg-error "'a.len' cannot be modified outside 'unsafe': the fields of an array are read-only" }
}

fn main() {
	mut a := [1, 2, 3]
	a.len++ // { dg-error "'a.len' cannot be modified outside 'unsafe'" }
	a.len += 5 // { dg-error "'a.len' cannot be modified outside 'unsafe'" }
	a.cap = 100 // { dg-error "'a.cap' cannot be modified outside 'unsafe'" }
	a.data = unsafe { nil } // { dg-error "'a.data' cannot be modified outside 'unsafe'" }
	unsafe {
		a.len = 2
	}
	shrink(mut a)
	println(a)
}
