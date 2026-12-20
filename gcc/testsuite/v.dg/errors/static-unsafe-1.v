// Static variables are for unsafe code, as with the official compiler.
fn safe() int {
	mut static n := 0 // { dg-error "static variables are supported only in translated code, 'unsafe\\{\\}' blocks, or in '@.unsafe. fn'" }
	n++
	return n
}

@[unsafe]
fn marked() int {
	mut static n := 0
	n++
	return n
}

fn block() int {
	unsafe {
		mut static n := 0
		n++
		return n
	}
}

fn main() {
	println(safe() + unsafe { marked() } + block())
}
