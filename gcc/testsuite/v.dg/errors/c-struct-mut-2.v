// What holds the C struct must be mutable.
struct C.timeval {
	tv_sec i64
}

struct Holder {
	t C.timeval
}

fn main() {
	mut h := Holder{}
	h.t.tv_sec = 3 // { dg-error "immutable" }
	t := C.timeval{}
	t.tv_sec = 4 // { dg-error "immutable" }
	println(h.t.tv_sec)
}
