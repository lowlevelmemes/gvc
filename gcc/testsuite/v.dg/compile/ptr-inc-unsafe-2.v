// With -fv-issue-compatible, ++ of a pointer outside unsafe is only
// warned about, as the official compiler does.
// { dg-options "-fv-issue-compatible" }
module main

fn walk(a &int) {
	mut p := unsafe { a }
	p++ // { dg-warning "pointer arithmetic is only allowed in .unsafe. blocks" }
	println(p == a)
}

fn main() {
	x := 1
	walk(&x)
}
