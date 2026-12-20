// { dg-do compile }
// Only a parameter that refers to an array or a map is indexed as that is, as
// the official compiler has it: an index of another reference is one of a
// pointer.

struct Hold {
	m &map[string]int
}

fn param(a &[]int, m &map[string]int) int {
	return a[0] + m['a']
}

fn main() {
	a := [1, 2]
	m := {
		'a': 1
	}
	r := &a
	println(r[0]) // { dg-error "pointer indexing is only allowed in 'unsafe' blocks" }
	q := &m
	println(q['a']) // { dg-error "pointer indexing is only allowed in 'unsafe' blocks" }
	h := Hold{&m}
	println(h.m['a']) // { dg-error "pointer indexing is only allowed in 'unsafe' blocks" }
	println((*r)[0] + unsafe { r[1] } + r[0..1].len)
	println(param(&a, &m))
}
