// With -fv-issue-compatible, what a printed reference refers to counts as
// being printed, so that an interface within it that holds it is circular at
// once.
// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// { dg-output-file "issue-print-ref-1.out" }
interface Named {
	name() string
}

struct S {
mut:
	n    int
	peer Named = Empty{}
}

struct Empty {}

struct Leaf {
	k int
}

fn (e Empty) name() string {
	return 'e'
}

fn (s &S) name() string {
	return 's'
}

fn main() {
	mut s := &S{
		n: 1
	}
	println(s)
	s.peer = s
	println(s)
	println('${s}')
	mut t := &S{
		n: 2
	}
	t.peer = s
	println(t)
	l := &Leaf{3}
	println(l)
	ls := [l, l]
	println(ls)
}
