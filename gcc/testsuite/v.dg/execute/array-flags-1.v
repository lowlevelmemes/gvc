// The flags of an array are an ArrayFlags, as in the official builtin
// module: unsafe code sets them, and the run time heeds nofree, nogrow,
// noscan_data and is_slice.
module main

fn main() {
	mut a := []int{cap: 2}
	unsafe { a.flags.set(.nogrow) }
	a << 1
	a << 2
	nogrow := a.flags.has(.nogrow)
	println('${a} ${nogrow}')
	unsafe {
		a.flags.set(.nofree)
		a.free()
	}
	println(a.len)
	b := [1, 2, 3]
	c := b[1..]
	slice := c.flags.has(.is_slice)
	println(slice)
	d := ['x']
	noscan := d.flags.has(.noscan_data)
	println(noscan)
	println(ArrayFlags.is_slice)
	mut e := [1, 2, 3]
	unsafe { e.flags.set(.nogrow) }
	e << 4
}

// { dg-do run }
// { dg-shouldfail "nogrow" }
// { dg-output ".1, 2. true(\r\n|\n|\r)2(\r\n|\n|\r)true(\r\n|\n|\r)false(\r\n|\n|\r)ArrayFlags\\{.is_slice\\}(\r\n|\n|\r)" }
// { dg-output ".*array with the flag `.nogrow` cannot grow in size, array required new size:4" }
