// As with the official V compiler, a map value that is a reference is read
// with or {}, or in unsafe: the value of a missing key would be null.
module main

struct Node {
mut:
	v int
}

fn main() {
	mut m := map[string]&Node{}
	m['a'] = &Node{1}
	m['a'].v = 5 // { dg-error "accessing a pointer map value requires an 'or \\{\\}' block outside 'unsafe'" }
	x := m['a'] // { dg-error "accessing a pointer map value requires an 'or \\{\\}' block outside 'unsafe'" }
	y := m['a'] or { &Node{3} }
	z := unsafe { m['a'] }
	if w := m['b'] {
		println(w.v)
	}
	println('${x.v} ${y.v} ${z.v}')
}
