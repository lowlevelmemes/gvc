// As with the official compiler, iterating a reference to an array or a
// map gives references to its elements, also with `mut`, where changes go
// through to the element; a mut parameter iterates its values, and the
// values of a map that are references or options stay what they are.
struct F {
mut:
	v int
}

fn by_param(a &[]F, m &map[string]F) {
	for x in a {
		println(typeof(x).name)
	}
	for _, x in m {
		println(typeof(x).name)
	}
}

fn mut_param(mut m &map[string]F, mut a &[]F) {
	for _, x in m {
		println(typeof(x).name)
	}
	for x in a {
		println(typeof(x).name)
	}
}

fn main() {
	mut arr := [F{1}]
	mut mp := {
		'a': F{2}
	}
	va := &arr
	vm := &mp
	for x in va {
		println(typeof(x).name)
	}
	for _, x in vm {
		println(typeof(x).name)
	}
	by_param(arr, mp)
	mut pm := &mp
	mut pa := &arr
	mut_param(mut pm, mut pa)
	mut refs := []&F{}
	for _, mut x in &mp {
		println(typeof(x).name)
		x.v = 5
		alias := x
		refs << alias
	}
	println(mp)
	refs[0].v = 6
	println(mp['a'].v)
	mut ints := [1, 2]
	mut vi := &ints
	for mut x in vi {
		x++
	}
	for mut x in &ints {
		x += 10
	}
	println(ints)
	mut opts := {
		'o': ?int(7)
	}
	for _, mut o in &opts {
		println(typeof(o).name)
		println(o or { 0 })
	}
}

// { dg-do run }
// { dg-output-file "for-ref-coll-1.out" }
