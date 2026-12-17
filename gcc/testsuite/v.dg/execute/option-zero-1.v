// As with the official V compiler, options start out as none, also in
// structs, fixed arrays and arrays made with len:, rather than as
// present zeros.
struct Inner {
	v ?int
}

struct Outer {
	inner Inner
	arr   [2]?int
	x     ?int
}

__global g ?int

fn main() {
	m := map[string]?int{}
	println(m['x'] == none)
	println(g == none)
	f := [2]?int{}
	println(f[1] == none)
	o := Outer{}
	println(o.inner.v == none)
	println(o.arr[0] == none)
	println(o.x or { 999 })
	a := [][2]?int{len: 1}
	println(a[0][1] == none)
	b := []?int{len: 2}
	println(b[1] == none)
}

// { dg-do run }
// { dg-output-file "option-zero-1.out" }
