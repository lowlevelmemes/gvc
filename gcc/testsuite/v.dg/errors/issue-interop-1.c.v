// { dg-do compile }
// { dg-options "-fv-issue-compatible" }
// A .c.v file may cast numbers to references, as with the official compiler,
// which checks most else there as in other files.

struct Va {
	n int
}

fn f(num int, p &Va) {
	q := &u8(num)
	r := &Va(num)
	s := &u8(C.EOF)
	println(isnil(q) || isnil(r) || isnil(s))
	println(p[0].n) // { dg-error "pointer indexing is only allowed in 'unsafe' blocks" }
}

fn main() {
	f(5, &Va{})
}
