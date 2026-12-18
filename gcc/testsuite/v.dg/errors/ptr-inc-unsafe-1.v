// ++ and -- of a pointer are pointer arithmetic, which needs unsafe, as
// + and - of pointers do.
module main

fn walk(a &int) {
	mut p := unsafe { a }
	p++ // { dg-error "pointer arithmetic is only allowed in .unsafe. blocks" }
	p-- // { dg-error "pointer arithmetic is only allowed in .unsafe. blocks" }
	unsafe {
		p++
	}
}

fn main() {
	x := 1
	walk(&x)
}
