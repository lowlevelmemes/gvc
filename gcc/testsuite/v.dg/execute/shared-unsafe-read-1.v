// Unsafe code reads shared values without locking them, and copies them, as
// with the official compiler, which a lock block would make safe.
struct Inner {
mut:
	n int
}

struct Outer {
mut:
	a shared Inner
	l shared []int
}

fn show(what string, shared i Inner) {
	rlock i {
		println('${what} ${i.n}')
	}
}

fn main() {
	mut h := Outer{
		a: Inner{3}
		l: [1, 2]
	}
	shared p := h.a
	lock p {
		p.n = 4
	}
	show('shares', shared h.a)
	shared q := unsafe { h.a }
	lock q {
		q.n = 5
	}
	show('copies', shared h.a)
	n := unsafe { h.a.n }
	k := unsafe { h.l[1] }
	m := unsafe { h.l.len }
	println('${n} ${k} ${m}')
	shared s := Inner{7}
	println(unsafe { s.n })
	c := unsafe { s }
	println(c.n)
	for x in unsafe { h.l } {
		println(x)
	}
	unsafe {
		shared l := [1]
		l << 2
		l[0]++
		len := l.len
		println(len)
		x := l[0]
		println(x)
	}
}

// { dg-output-file "shared-unsafe-read-1.out" }
