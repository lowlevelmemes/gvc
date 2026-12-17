// The unsafe methods of arrays and maps that the official builtin module
// has: clone_to_depth, repeat_to_depth, reset, pointers and map free.
module main

fn main() {
	mut arr := [[1, 2], [3]]
	c := unsafe { arr.clone_to_depth(1) }
	arr[0][0] = 99
	println('${c.len} ${arr}')
	c0 := unsafe { arr.clone_to_depth(0) }
	println(c0.len)
	r := unsafe { [1, 2].repeat_to_depth(3, 0) }
	println(r)
	rr := unsafe { [[1], [2]].repeat_to_depth(2, 1) }
	println(rr)
	mut nested := [[[1]], [[2, 3]]]
	deep := unsafe { nested.repeat_to_depth(2, 2) }
	nested[0][0][0] = 7
	println('${deep} ${nested}')
	mut z := [1, 2, 3]
	unsafe { z.reset() }
	println(z)
	mut zs := ['a', 'b']
	unsafe { zs.reset() }
	println(zs.len)
	ps := unsafe { [10, 20].pointers() }
	println('${ps.len} ${unsafe { *(&int(ps[1])) }}')
	ss := ['x', 'y']
	cs := unsafe { ss.clone_to_depth(1) }
	println(cs.len)
	mut m := {
		'a': 1
		'b': 2
	}
	unsafe { m.free() }
	println(m.len)
}

// { dg-do run }
// { dg-output-file "array-unsafe-1.out" }
