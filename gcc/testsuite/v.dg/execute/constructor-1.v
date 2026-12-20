// { dg-do run }
// { dg-output-file "constructor-1.out" }
// A @[_constructor] function runs before main, and can use C functions and
// what needs no initialization at run time.

struct Point {
	x i32
	y i32
}

__global (
	point = Point{4, 7}
	count = i32(4)
	size  = u64(0)
)

@[before_vinit]
fn next(n i32) i32 {
	return n + 1
}

@[_constructor]
fn early() {
	count = next(count) * point.y
	size = unsafe { C.strlen(c'before main') }
}

fn main() {
	println('main ${count} ${size}')
}
