// A `mut value T` parameter passed on to another one keeps its T, also where
// it is a reference, as with the official compiler.
fn show[T](mut v T) {
	println(T.name)
}

fn fwd[T](mut v T) {
	println(T.name)
	show(mut v)
}

fn set[T](mut v T) {
	$if T.indirections != 0 {
		unsafe {
			*v = 2
		}
	}
}

fn outer[T](mut v T) {
	set(mut v)
}

fn main() {
	mut n := 1
	mut r := &n
	fwd(mut r)
	fwd[&int](mut r)
	fwd(mut n)
	outer[&int](mut r)
	println(n)
}

// { dg-output-file "generic-mut-fwd-1.out" }
