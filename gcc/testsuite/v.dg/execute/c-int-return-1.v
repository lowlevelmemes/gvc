// A C function that a V declaration says returns int returns a C int,
// which is widened to V's int: -1 stays -1.
fn C.close(fd int) int
fn C.abs(x int) int

fn main() {
	r := C.close(-1)
	println(r)
	println(r < 0)
	println(C.abs(-5))
	println(i64(C.abs(-2147483647)))
}

// { dg-output-file "c-int-return-1.out" }
