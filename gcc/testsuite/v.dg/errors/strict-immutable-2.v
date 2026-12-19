// What the official compiler still refuses, in the strictly conforming mode:
// references left null in literals of structs that are no instances of generic
// ones, also inside them, and changes to what is immutable itself.
struct Node {
	x int
}

struct Holder {
	p &Node
}

struct Outer {
	h Holder // { dg-error "reference field 'Holder.p' must be initialized" }
}

struct Counter {
	a []int
mut:
	n int
}

fn (mut c Counter) one() {
	c.n++
}

fn main() {
	a := Holder{} // { dg-error "reference field 'Holder.p' must be initialized" }
	b := Outer{}
	d := Counter{}
	d.one() // { dg-error "immutable" }
	for mut x in d.a { // { dg-error "immutable" }
		x++
	}
	mut p := &d // { dg-error "'d' is immutable, cannot have a mutable reference to it" }
	mut e := Counter{}
	e.a = [1] // { dg-error "field 'a' of struct 'Counter' is immutable" }
	f := &u8(0) // { dg-error "cannot null cast a pointer" }
	println('${a} ${b} ${p} ${f}')
}

// { dg-options "-fv-strictly-conforming" }
