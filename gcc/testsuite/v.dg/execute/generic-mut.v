// A `mut value T` parameter of a generic T takes any type, and a reference,
// passed with `mut &value` or as a reference variable, passes the value
// that it refers to; in the function, *value is the value of type T, also
// when T is a reference, as with the official V compiler.
fn inc[T](mut v T) T {
	v += 1
	return v
}

fn set[T](mut here T, value T) {
	unsafe {
		*here = value
	}
}

struct S {
	x int
}

fn main() {
	mut n := u64(5)
	println(inc(mut n))
	println(inc(mut &n))
	mut p := &n
	println(inc(mut p))
	println(n)
	mut slots := []&S{len: 3, init: unsafe { nil }}
	s := &S{
		x: 7
	}
	set[&S](mut &slots[1], s)
	println(slots[1].x)
	set(mut n, 42)
	println(n)
	println(typeof(inc(mut p)).name)
}

// { dg-do run }
// { dg-output-file "generic-mut.out" }
