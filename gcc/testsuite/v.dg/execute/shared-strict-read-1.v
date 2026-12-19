// As with the official compiler, what shared values hold is read without a
// lock in the strictly conforming mode, but for arguments and receivers.
struct S {
mut:
	n int
	a []int
}

struct H {
mut:
	a shared S
	l shared []int
}

fn main() {
	mut h := H{
		a: S{3, [5, 6]}
		l: [1, 2]
	}
	shared s := S{7, [8]}
	shared l := [1, 2, 3]
	x := h.a.n + 1
	y := h.a
	if h.a.n == 3 && s.n == 7 {
		println('${x} ${y.n}')
	}
	mut z := 0
	z = s.n
	z += h.a.n
	println(z)
	b := s.a[0]
	c := h.a.a[1]
	println(b + c)
	for i in h.l {
		println(i)
	}
	d := l.map(it * 2)
	e := h.l.filter(it > 1)
	println(d.len + e.len)
	println(l.clone().len)
	println(l.reverse().first())
	mut w := S{}
	w = s
	println(w.n)
	f := [s.n, h.a.n]
	println(f)
	assert s.n == 7
	g, k := s.n, l[0]
	println(g + k)
}

// { dg-do run }
// { dg-options "-fv-strictly-conforming" }

// { dg-output-file "shared-strict-read-1.out" }
