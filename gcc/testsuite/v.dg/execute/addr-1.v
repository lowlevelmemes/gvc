// { dg-do run }
// __addr(x) is &x, in unsafe code.

struct Pt {
	x int
}

fn ret() &int {
	a := 4
	return unsafe { __addr(a) }
}

fn main() {
	p := ret()
	println(*p)
	q := Pt{3}
	r := unsafe { __addr(q) }
	println(r.x)
	println(typeof(r).name)
}

// { dg-output-file "addr-1.out" }
