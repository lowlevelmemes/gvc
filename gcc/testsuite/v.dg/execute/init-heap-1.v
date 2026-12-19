// { dg-do run }
// The locals of the blocks of initializers whose address is their value live
// on.
struct Foo {
mut:
	n int
	a [3]int
}

__global g1 = unsafe {
	mut f := Foo{ n: 5 }
	f.n = 6
	&f
}
__global g2 = unsafe {
	mut f := Foo{ n: 7 }
	f.a[1] = 8
	p := &f
	p
}
__global g3 = unsafe {
	mut f := Foo{ n: 9 }
	f.a[2] = 10
	&f.a
}
__global g4 = unsafe {
	mut f := [3][2]int{}
	f[1][0] = 11
	&f[1]
}

const c1 = if true {
	mut x := Foo{ n: 12 }
	x.a[1] = 13
	&x
} else {
	&Foo{}
}

fn pick(c bool) &int {
	mut f := Foo{ n: 5 }
	mut g := Foo{ n: 6 }
	f.a[1] = 14
	g.a[1] = 15
	return if c { &f.a[1] } else { &g.a[1] }
}

fn last(p ?&int) &int {
	mut f := Foo{ n: 16 }
	f.a[0] = 17
	return p or { &f.n }
}

fn clobber(n int) int {
	mut a := [64]int{}
	for i in 0 .. 64 {
		a[i] = n + i
	}
	return a[n % 64]
}

fn main() {
	a := pick(true)
	b := pick(false)
	c := last(none)
	println(clobber(3))
	println('${g1.n} ${g2.n} ${g2.a[1]} ${unsafe { g3[2] }} ${unsafe { g4[0] }}')
	println('${c1.n} ${c1.a[1]}')
	println('${*a} ${*b} ${*c}')
}

// { dg-output-file "init-heap-1.out" }
