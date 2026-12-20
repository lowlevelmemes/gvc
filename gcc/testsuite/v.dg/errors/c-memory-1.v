// Calls of C functions that access memory as their arguments say need unsafe,
// as V's documentation has it.
fn C.strlen(&char) usize // { dg-warning "deprecated" }
fn C.free(voidptr)
fn C.memcpy(voidptr, voidptr, u64) voidptr
fn C.getpid() i32

fn main() {
	a := [1, 2]
	b := [3, 4]
	C.free(a.data) // { dg-error "'C.free' must be called from an 'unsafe' block, as nothing checks the memory that it accesses" }
	C.memcpy(a.data, b.data, 1000) // { dg-error "'C.memcpy' must be called from an 'unsafe' block" }
	n := unsafe { C.strlen(c'abc') }
	println('${n} ${C.getpid() > 0}')
}
