// The elements of an array made without init: hold zero values, which for
// references, functions and interfaces, and structs with such fields that
// have no default, would be null: as the official V compiler warns about
// references and interfaces, such arrays need init:, or unsafe.
module main

interface Shape {
	area() int
}

struct Square {
	side int
}

fn (s Square) area() int {
	return s.side * s.side
}

struct Node {
	next &Node
}

struct Holder {
	n Node
}

struct Defaulted {
	p &int = unsafe { nil }
	x int
}

fn main() {
	a := []&int{len: 3} // { dg-error "arrays of references need to be initialized right away" }
	b := []Shape{len: 2} // { dg-error "arrays of interfaces need to be initialized right away" }
	c := [2]&int{} // { dg-error "fixed arrays of references need to be initialized right away" }
	d := []Node{len: 2} // { dg-error "reference field 'Node.next' must be initialized \\(part of struct 'Node'\\)" }
	e := []Holder{len: 1} // { dg-error "reference field 'Node.next' must be initialized \\(part of struct 'Holder'\\)" }
	x := 5
	f := []&int{len: 3, init: &x}
	g := []Shape{len: 2, init: Square{2}}
	h := unsafe { []&int{len: 3} }
	m := unsafe { []Node{len: 2} }
	n := unsafe { [2]Holder{} }
	i := []&int{cap: 3}
	j := []Defaulted{len: 2}
	k := []fn () int{len: 2} // { dg-error "arrays of functions need to be initialized right away" }
	l := [2]fn () int{} // { dg-error "fixed arrays of functions need to be initialized right away" }
	println('${a.len} ${b.len} ${c.len} ${d.len} ${e.len} ${f.len} ${g.len} ${h.len} ${i.len} ${j.len} ${k.len} ${l.len} ${m.len} ${n.len}')
}
