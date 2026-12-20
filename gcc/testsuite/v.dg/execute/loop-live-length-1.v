// { dg-do run }
// { dg-output-file "loop-live-length-1.out" }
// A loop over an array goes on over the elements that its body appends, and
// stops where the body removes them, wherever the array is.  One in a sum
// type is copied, as the body may give the sum another value.

type Sum = []int | string

struct World {
mut:
	a []int
	s Sum
	t string
	o ?[]int
}

fn param(mut a []int) int {
	mut n := 0
	for x in a {
		n++
		if n < 10 {
			a << x
		}
	}
	return n
}

fn main() {
	mut w := World{
		a: [1, 2, 3]
		s: [1, 2, 3]
		t: 'abc'
		o: [1, 2, 3]
	}
	mut n := 0
	for x in w.a {
		n++
		if n < 10 {
			w.a << x
		}
	}
	println('${n} ${w.a.len}')
	n = 0
	for i, mut x in w.a {
		n++
		x += i
		if w.a.len > 4 {
			w.a.delete_last()
		}
	}
	println('${n} ${w.a}')
	mut b := [1, 2, 3]
	println('${param(mut b)} ${b.len}')
	mut c := [[1, 2, 3]]
	n = 0
	for x in c[0] {
		n++
		if n < 10 {
			c[0] << x
		}
	}
	println('${n} ${c[0].len}')
	n = 0
	for x in w.t {
		n++
		if n < 10 {
			w.t += x.ascii_str()
		}
	}
	println('${n} ${w.t.len}')
	n = 0
	if mut w.s is []int {
		for x in w.s {
			n += x
			w.s = 'a string'
		}
	}
	println('${n} ${w.s}')
	n = 0
	if w.o != none {
		for x in w.o {
			n += x
			w.o = none
		}
	}
	println(n)
}
