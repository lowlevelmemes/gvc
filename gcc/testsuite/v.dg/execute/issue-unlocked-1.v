// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// { dg-output-file "issue-unlocked-1.out" }
// Changes to shared values that the official compiler does not find.

struct Data {
mut:
	a []int
	n int
}

fn main() {
	shared t := Data{
		a: [1]
		n: 2
	}
	t.a << 4
	p := &t.n
	println(*p)
	rlock t {
		println(t.a)
	}
}
