// delete() moves the elements of an array in place and clears those left
// behind, but gives a slice elements of its own first.
struct P {
mut:
	ranges []int
}

fn main() {
	mut a := [1, 2, 3]
	b := a
	a[0] = 9
	println(b[0])
	mut p := &P{
		ranges: [1, 2, 3]
	}
	r := p.ranges
	p.ranges.delete(0)
	println(r.len)
	println(r)
	println(voidptr(r.data) == voidptr(p.ranges.data))
	slices()
}

fn slices() {
	mut a := [1, 2, 3, 4]
	mut s := a[1..3]
	s.delete(0)
	println(a)
	println(s)
	mut b := [5, 6, 7]
	c := b
	b.delete_last()
	println(c)
}

// { dg-do run }
// { dg-output-file "array-delete.out" }
