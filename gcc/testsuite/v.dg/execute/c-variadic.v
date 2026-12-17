// A named ...voidptr parameter of a C function, as the official builtin
// module declares C.printf with, makes it variadic in C: its variadic
// arguments are of any type.
fn C.snprintf(str &char, size uint, const_format &char, opt ...voidptr) i32

fn main() {
	mut buf := [32]u8{}
	n := unsafe { C.snprintf(&char(&buf[0]), 32, c'%d %s %llx', 5, c'str', u64(255)) }
	println(n)
	println(unsafe { tos(&buf[0], n) })
}

// { dg-do run }
// { dg-output-file "c-variadic.out" }
