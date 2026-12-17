// The builtin module declares the functions of the C library, which
// every module can call without declaring them; a module's own
// declaration of one takes precedence in that module.
fn C.strlen(s &char) u64

fn main() {
	n := unsafe { C.strlen(c'abcd') }
	println(typeof(n).name)
	println(n + u64(1))
	c := unsafe { C.strncmp(c'ab', c'ac', 2) }
	println(typeof(c).name)
	println(c < 0)
	mut buf := [4]u8{}
	unsafe { C.memset(&buf[0], 65, 2) }
	println(buf[1])
}

// { dg-do run }
// { dg-output-file "c-decls.out" }
