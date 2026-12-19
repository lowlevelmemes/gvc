// With -fv-issue-compatible, what the official V compiler accepts and gvc
// does not otherwise runs as with the official compiler, and without a
// garbage collector, a growing array moves its elements.
module main

struct S {
	x int
}

struct Inner {
mut:
	n int
}

struct Outer {
	inner Inner
}

fn (mut i Inner) bump() {
	i.n++
}

fn take(s &S) int {
	return s.x
}

fn main() {
	mut a := []int{}
	for i in 0 .. 1000 {
		a << i
	}
	mut sum := 0
	for x in a {
		sum += x
	}
	println('${sum} ${a.len} ${a[999]}')
	s := S{3}
	vp := voidptr(&s)
	mut r := &S(unsafe { nil })
	r = vp
	println('${r.x} ${take(vp)}')
	mut o := Outer{}
	o.inner.bump()
	println(o.inner.n)
	base := [1, 2, 3]
	mut al := base
	al[0]++
	println(base)
	shared m := map[string]int{}
	m['a'] = 1
	m['b'] = 2
	mut total := 0
	for _, v in m {
		total += v
	}
	println(total)
	shared sa := [1, 2]
	sa << 3
	rlock sa {
		println(sa)
	}
}

// { dg-do run }
// { dg-options "-fv-issue-compatible -fv-gc=none" }
// { dg-output-file "issue-compatible-1.out" }
