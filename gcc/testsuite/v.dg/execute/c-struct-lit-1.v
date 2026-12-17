// Literals of C structs whose names are in lower case, as C.tm or
// C.timespec, as with the official V compiler.
module main

pub struct C.timespec {
pub mut:
	tv_sec  i64
	tv_nsec i64
}

fn mk() C.timespec {
	mut ts := C.timespec{
		tv_sec: 5
	}
	ts.tv_nsec = 3
	return ts
}

fn main() {
	t := mk()
	println(t.tv_sec + t.tv_nsec)
}

// { dg-do run }
// { dg-output-file "c-struct-lit-1.out" }
