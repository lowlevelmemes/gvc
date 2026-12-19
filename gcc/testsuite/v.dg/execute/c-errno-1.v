// C.errno, a macro in C, needs no declaration, as with the official
// compiler.
fn C.open(path &char, flags i32, mode ...int) i32

fn failing() int {
	C.open(c'/no/such/file', 0)
	return C.errno
}

fn main() {
	C.errno = 0
	println(C.errno)
	println(C.open(c'/no/such/file', 0))
	e := C.errno
	println(e)
	println(typeof(e).name)
	if C.errno == 2 {
		println('no such file')
	}
	saved := C.errno
	C.errno = 22
	println('errno ${C.errno}')
	C.errno = saved
	println(C.errno + 1)
	println(failing())
}

// { dg-output-file "c-errno-1.out" }
