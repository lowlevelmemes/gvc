// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// { dg-output-file "issue-stale-cast-1.out" }
// Smart casts of values that were replaced are not checked.

type Sm = int | string

struct Box {
mut:
	s Sm
}

fn main() {
	mut b := Box{Sm(3)}
	p := &b
	if mut b.s is int {
		unsafe {
			mut q := p
			q.s = Sm('abcdef')
		}
		println(b.s != 3)
	}
	println('end')
}
