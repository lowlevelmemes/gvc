// What a `mut` parameter is assigned may be written to, as the official
// compiler has it.
// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// { dg-output-file "issue-mut-param-alias-1.out" }

struct Box {
mut:
	e []int
}

fn set(rhs Box, mut b Box) {
	b = rhs
	b.e[0] = 7
}

fn main() {
	r := Box{[1, 2]}
	mut b := Box{[3, 4]}
	set(r, mut b)
	println(b)
	println(r)
}
