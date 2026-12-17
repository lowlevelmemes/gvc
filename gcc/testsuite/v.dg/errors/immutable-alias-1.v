// As with the official V compiler, a mutable variable initialized with an
// immutable value shares its arrays and maps, which cannot be written to
// through it outside unsafe.
module main

struct Bag {
mut:
	items []int
}

const table = [1, 2, 3]

fn change(a []int, bag Bag) {
	mut b := a
	b[0] = 5 // { dg-error "'b' aliases mutable data from an immutable value" }
	mut c := bag
	c.items[0] = 6 // { dg-error "'c.items' aliases mutable data from an immutable value" }
	unsafe {
		b[1] = 7
	}
	mut d := a.clone()
	d[0] = 8
}

fn main() {
	mut t := table
	t[0]++ // { dg-error "'t' aliases mutable data from an immutable value" }
	mut m := {
		'k': 1
	}
	n := m.clone()
	mut o := n // { dg-error "cannot copy map: call 'move' or 'clone' method" }
	o['k'] = 2 // { dg-error "'o' aliases mutable data from an immutable value" }
	m['k'] = 3
	change([1, 2], Bag{})
}
