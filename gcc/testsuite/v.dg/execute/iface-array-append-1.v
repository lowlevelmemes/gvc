// Appending to an array of an interface: an array of the interface and an
// array literal of values that implement it append their elements, any
// other array is one element, as with the official compiler.
module main

interface Foo {}

fn cat[T](a []T, b ...T) []T {
	mut m := []T{cap: a.len + b.len}
	m << a
	m << b
	return m
}

fn main() {
	mut arr := []Foo{}
	other := [Foo(1), Foo('x')]
	arr << other
	println(arr)
	mut lit := []Foo{}
	lit << ['a', 'b']
	println(lit)
	mut whole := []Foo{}
	s := ['a', 'b']
	whole << s
	println(whole)
	mut c := []Foo{}
	c << [Foo(1)]
	d := [Foo(2), Foo(3)]
	c << d
	println(c)
	r := cat([]Foo{}, 'abc', 0)
	println(r)
	println(cat(r, Foo(1)))
}

// { dg-do run }
// { dg-output-file "iface-array-append-1.out" }
