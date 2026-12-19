// The fields of a C struct are as mutable as the value that holds them, as
// with the official compiler, whose declarations in V seldom say `mut`.
struct C.timeval {
	tv_sec  i64
	tv_usec i64
}

struct Holder {
mut:
	t C.timeval
}

fn change(mut t C.timeval) {
	t.tv_usec = 9
}

fn main() {
	mut t := C.timeval{}
	t.tv_sec = 5
	t.tv_sec++
	change(mut t)
	println(t.tv_sec + t.tv_usec)
	mut h := Holder{}
	h.t.tv_sec = 3
	h.t.tv_usec += 4
	println(h.t.tv_sec + h.t.tv_usec)
}

// { dg-output-file "c-struct-mut-1.out" }
