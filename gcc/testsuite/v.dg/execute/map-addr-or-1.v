// `&m[k] or { ... }` is the address of the value in the map, or what the
// block gives when the key is missing, as with the official compiler.
module main

struct O {
mut:
	x int
}

fn main() {
	mut m := map[string]O{}
	m['a'] = O{1}
	p1 := unsafe { &m['a'] or { nil } }
	p3 := unsafe { &m['zz'] or { nil } }
	println(p1 == unsafe { nil })
	println(p3 == unsafe { nil })
	println(typeof(p1).name)
	println(m.len)
	unsafe {
		p1.x = 5
	}
	println(m['a'].x)
	mut spare := O{7}
	p4 := unsafe { &m['zz'] or { &spare } }
	println(p4.x)
	mp := &m
	p5 := unsafe { &mp['a'] or { nil } }
	println(p5.x)
}

// { dg-do run }
// { dg-output-file "map-addr-or-1.out" }
