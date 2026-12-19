// As with the official compiler, in the strictly conforming mode an
// element of a shared array is assigned, or passed as an argument, only in
// a lock block.
fn take(x int) int {
	return x
}

fn main() {
	shared a := [1, 2, 7, 5]
	w := take(a[1]) // { dg-error "must be 'rlock'ed or 'lock'ed to be passed as non-mut argument" }
	a[0] = 9 // { dg-error "needs an explicit 'lock' or 'rlock' block" }
	println(a[2]) // { dg-error "to be used as non-mut argument to print" }
	println(w)
}

// { dg-options "-fv-strictly-conforming" }
