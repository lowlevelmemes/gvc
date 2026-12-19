// Unsafe code may pass an immutable field as a mut argument, as it may
// assign to it.
struct Big {
	digits []u64
}

fn fill(mut d []u64) {
	d[0] = 7
}

fn main() {
	mut r := Big{
		digits: []u64{len: 2}
	}
	unsafe { fill(mut r.digits) }
	println(r.digits)
	s := Big{
		digits: []u64{len: 1}
	}
	unsafe { fill(mut s.digits) }
	println(s.digits)
}

// { dg-output-file "unsafe-mut-field-1.out" }
