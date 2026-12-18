// References to interfaces compare what they refer to, also immutable
// reference parameters of them, as with the official compiler, where those
// of structs compare by address, as V's documentation has it; and `&T(x)`
// of a value is a new value, not the address of a place.
module main

interface Foo {}

struct Point {
	x int
}

fn f(mut a Foo, b &Foo, c Foo) {
	println(a == unsafe { &Foo(1) })
	println(b == unsafe { &Foo(1) })
	x := unsafe { &Foo(1) }
	println(b == x)
	println(c == Foo(1))
}

fn same(a &Point, b &Point) bool {
	return a == b
}

fn main() {
	mut arg := Foo(1)
	f(mut arg, arg, arg)
	y := &arg
	z := unsafe { &Foo(1) }
	println(y == z)
	p := Point{1}
	q := Point{1}
	println(same(p, q))
	println(same(p, p))
}

// { dg-do run }
// { dg-output-file "iface-ref-compare-1.out" }
