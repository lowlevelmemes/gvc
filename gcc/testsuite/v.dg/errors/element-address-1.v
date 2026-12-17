// As with the official V compiler, the address of a map value, or of what
// one holds, and that of an element of a mutable dynamic array, or of a
// field of one, need unsafe, as the map or the array moves them when it
// grows.
module main

struct Item {
mut:
	n int
}

fn first(mut a []int) &int {
	return &a[0] // { dg-error "cannot take the address of mutable array elements outside unsafe blocks" }
}

fn read_only(a []int) &int {
	return &a[1]
}

fn main() {
	mut a := [1, 2, 3]
	_ := &a[0] // { dg-error "cannot take the address of mutable array elements outside unsafe blocks" }
	mut items := [Item{1}]
	_ := &items[0].n // { dg-error "cannot take the address of mutable array elements outside unsafe blocks" }
	_ := unsafe { &items[0] }
	b := [1, 2]
	_ := &b[0]
	mut ptrs := [&Item{2}]
	_ := &ptrs[0]
	mut m := {
		'k': Item{3}
	}
	_ := &m['k'] // { dg-error "cannot take the address of map values outside 'unsafe'" }
	_ := &m['k'].n // { dg-error "cannot take the address of map values outside 'unsafe'" }
	_ := unsafe { &m['k'] }
	println(first(mut a))
	println(read_only(b))
}
