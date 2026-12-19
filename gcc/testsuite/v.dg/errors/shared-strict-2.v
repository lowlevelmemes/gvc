// As with the official compiler, in the strictly conforming mode shared values
// are locked to be passed, printed, the receivers of methods and changed, but
// for `<<` to an array in a variable and `++` and `--` of its elements.
struct S {
mut:
	n int
}

fn (s S) get() int {
	return s.n
}

struct H {
mut:
	a shared S
	l shared []int
}

fn take(n int) int {
	return n
}

fn main() {
	mut h := H{}
	shared s := S{7}
	shared l := [1, 2, 3]
	x := take(h.a.n) // { dg-error "'h.a' is 'shared' and must be 'rlock'ed or 'lock'ed to be passed as non-mut argument" }
	y := h.a.get() // { dg-error "'h.a' is 'shared' and must be 'rlock'ed or 'lock'ed to be used as non-mut receiver" }
	z := '${s.n}' // { dg-error "'s' is 'shared' and must be 'rlock'ed or 'lock'ed to be used as non-mut interpolation object" }
	println(s.n) // { dg-error "'s' is 'shared' and must be 'rlock'ed or 'lock'ed to be used as non-mut argument to print" }
	w := s // { dg-error "'s' is 'shared' and must be 'rlock'ed or 'lock'ed to be used as non-mut right-hand side of assignment" }
	h.l << 4 // { dg-error "needs an explicit 'lock' or 'rlock' block" }
	l.delete(0) // { dg-error "'l' is 'shared' and must be" }
	l.sort() // { dg-error "'l' is 'shared' and must be" }
	l = [4] // { dg-error "needs an explicit 'lock' or 'rlock' block" }
	l << 4
	l[0]++
	println('${x} ${y} ${z}')
}

// { dg-options "-fv-strictly-conforming" }
