// An alias of a reference to a C struct has the methods of the struct.
struct C.timeval {
	tv_sec int
}

fn (c C.timeval) read() int {
	return c.tv_sec
}

type TimeRef = &C.timeval

type Again = TimeRef

fn (t Again) twice() int {
	return t.tv_sec * 2
}

fn main() {
	v := C.timeval{
		tv_sec: 17
	}
	r := TimeRef(&v)
	println(r.read())
	println(Again(r).twice())
}

// { dg-output-file "c-ref-alias-1.out" }
