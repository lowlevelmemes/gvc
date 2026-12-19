// The last statement of a block, which may be the block's value, locks the
// shared map that it changes by itself too, as V documents; a shift of an
// element that is an integer still is that value.
struct Other {
mut:
	n int
}

fn main() {
	shared m := {
		'a': 1
	}
	shared l := {
		'a': [1]
	}
	shared o := Other{}
	if m.len == 1 {
		m['a']++
	}
	if m.len == 1 {
		l['a'] << 3
	}
	match m.len {
		1 { m['a']++ }
		else { m.delete('a') }
	}
	lock o {
		m['b']++
	}
	for i in 0 .. 2 {
		l['a'] << i
	}
	if m.len == 2 {
		m.delete('b')
	}
	f := fn [shared m] () {
		m['c']++
	}
	f()
	println(m['a'])
	println(l['a'])
	println(m.len)
	x := if l.len == 1 { m['a'] << 2 } else { 0 }
	println(x)
	y := match l.len {
		1 { m['a'] }
		else { 0 }
	}
	println(y)
}

// { dg-output-file "shared-last-stmt-1.out" }
