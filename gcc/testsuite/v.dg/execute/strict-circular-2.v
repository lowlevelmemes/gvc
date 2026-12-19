// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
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

// { dg-output-file "strict-circular-2.out" }
