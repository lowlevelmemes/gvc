// free() frees what arrays and strings own, not what slices share with
// the array that they were taken from, and leaves them empty; on a struct
// without a free() method of its own it does nothing.  Without a garbage
// collector, growing arrays move their elements.
// { dg-options "-fv-gc=none" }
import strings

struct Inner {
mut:
	items []int
}

fn main() {
	mut x := &Inner{
		items: [1, 2, 3]
	}
	unsafe { x.free() }
	println(x.items.len)
	mut a := [1, 2]
	for i in 0 .. 100 {
		a << i
	}
	mut sl := a[2..5]
	unsafe { sl.free() }
	println(a[3])
	sl << 7
	println(sl.len)
	unsafe { a.free() }
	println(a.len)
	mut s := 'abc'.repeat(2)
	unsafe { s.free() }
	println(s.len)
	mut b := strings.new_builder(4)
	b.write_string('hello')
	unsafe { b.free() }
	println(b.len)
}

// { dg-do run }
// { dg-output-file "free.out" }
