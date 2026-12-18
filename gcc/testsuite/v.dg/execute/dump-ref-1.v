// dump shows the source text of its argument, a string without quotes,
// a reference as `&` and the value, or `&nil`, a voidptr as its address
// without 0x, and mutable parameters and shared variables with `&`.
module main

struct Point {
mut:
	x int
}

fn (mut p Point) show() {
	dump(p)
}

fn change(mut a []int, mut p Point) {
	dump(a)
	dump(p)
	dump(a.len)
	dump(p.x)
}

fn get() ?&int {
	return none
}

fn main() {
	i := 42
	dump(i)
	ir := &i
	dump(ir)
	irr := &ir
	dump(irr)
	dump(&irr)
	s := 'hi'
	ps := &s
	dump(s)
	dump(ps)
	dump(&ps)
	np := &Point(unsafe { nil })
	dump(np)
	nnp := &np
	dump(nnp)
	dump(voidptr(u64(42)))
	dump(voidptr(unsafe { nil }))
	mut arr := [1, 2]
	mut p := Point{3}
	change(mut arr, mut p)
	p.show()
	for mut x in arr {
		dump(x)
	}
	shared sp := Point{4}
	rlock sp {
		dump(sp)
		dump(sp.x)
	}
	dump( arr [0] )
	dump(1 + 2)
	doubled := dump(arr.map(it * 2))
	println(doubled)
	five := 5
	dump(?&int(&five))
	dump(get() or { &five })
	dump(main)
}

// { dg-do run }
// { dg-output-file "dump-ref-1.out" }
