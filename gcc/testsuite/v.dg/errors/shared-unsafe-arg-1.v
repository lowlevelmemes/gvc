// Unsafe code too locks the shared values that it passes to functions and
// changes, as with the official compiler.
struct S {
mut:
	n int
}

fn take(s S) int {
	return s.n
}

fn main() {
	shared s := S{7}
	x := unsafe { take(s) } // { dg-error "'s' is 'shared' and must be 'rlock'ed or 'lock'ed to be passed as non-mut argument" }
	unsafe {
		s.n = 4 // { dg-error "'s' is 'shared' and needs an explicit 'lock' or 'rlock' block" }
	}
	println(x)
}
