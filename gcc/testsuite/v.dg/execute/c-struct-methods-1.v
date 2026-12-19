// The methods of a C struct and those of an alias of the same name are
// different functions.
struct C.timeval {
	tv_sec int
}

type Timeval = C.timeval

fn (c C.timeval) read() int {
	return c.tv_sec
}

fn (c Timeval) read() int {
	return c.tv_sec + 100
}

fn (c C.timeval) conv[T](marker T) int {
	return c.tv_sec
}

fn (c Timeval) conv[T](marker T) int {
	return c.tv_sec + 200
}

fn (c Timeval) only[T](marker T) int {
	return c.tv_sec + 300
}

fn (c &C.timeval) same(other &C.timeval) bool {
	return voidptr(c) == voidptr(other)
}

fn main() {
	v := C.timeval{
		tv_sec: 17
	}
	println(v.read())
	println(v.conv[int](1))
	s := Timeval(v)
	println(s.read())
	println(s.conv[int](1))
	println(s.only[int](1))
	println(v.same(&v))
	r := v.read
	println(r())
}

// { dg-output-file "c-struct-methods-1.out" }
