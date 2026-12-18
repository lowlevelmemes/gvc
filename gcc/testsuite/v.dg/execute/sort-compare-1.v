// In strictly conforming mode, sort_with_compare takes what the official
// compiler's fn (voidptr, voidptr) int takes.
// { dg-options "-fv-strictly-conforming" }
fn main() {
	mut a := []int{}
	a.sort_with_compare(fn (sa &string, sb &string) int {
		return (*sa).len - (*sb).len
	})
	println(a.len)
	mut b := [3, 1, 2]
	b.sort_with_compare(fn (x voidptr, y voidptr) int {
		return unsafe { *&int(x) - *&int(y) }
	})
	println(b)
}

// { dg-do run }
// { dg-output "0(\r\n|\n|\r)\\\[1, 2, 3\\\]" }
