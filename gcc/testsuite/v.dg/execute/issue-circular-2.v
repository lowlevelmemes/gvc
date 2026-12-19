// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// A struct variable that refers to itself.
struct Link {
mut:
	next &Link = unsafe { nil }
}

fn main() {
	mut a := Link{}
	a.next = &a
	println(a)
	println('${a}')
	b := &Link{}
	println(b)
}

// { dg-output-file "issue-circular-2.out" }
