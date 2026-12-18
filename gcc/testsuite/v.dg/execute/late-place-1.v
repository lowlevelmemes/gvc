// The place that an assignment or an append changes in an array or a map
// is resolved after its operands, which can move it, but for its indexes,
// which are evaluated first; and a write to a field of a value in a map of
// maps looks the outer maps up, as with the official compiler.
module main

struct P {
mut:
	x int
	l []int
}

fn idx() int {
	println('idx')
	return 0
}

fn grow(mut a []int) int {
	println('grow')
	for i in 0 .. 1000 {
		a << i
	}
	return 3
}

fn replace_outer(mut m map[string]map[string][]int) int {
	m['a'] = {
		'fresh': [7]
	}
	return 6
}

fn delete_outer(mut m map[string]map[string][]int) string {
	m.delete('a')
	return 'k'
}

fn replace_int_outer(mut m map[string]map[string]int) int {
	m['a'] = {
		'fresh': 7
	}
	return 3
}

fn main() {
	mut a := []int{cap: 1}
	a << 10
	a[idx()] = grow(mut a)
	println('${a[0]} ${a.len}')
	mut b := []int{cap: 1}
	b << 10
	b[0] += grow(mut b)
	println(b[0])
	mut m := map[string]map[string][]int{}
	m['a']['k'] << 1
	m['a']['k'] << replace_outer(mut m)
	println(m)
	mut d := map[string]map[string][]int{}
	d['a']['old'] << 1
	d['a'][delete_outer(mut d)] << 2
	println(d)
	mut n := map[string]map[string]int{}
	n['a']['k'] = 1
	n['a']['k'] += replace_int_outer(mut n)
	println(n)
	mut f := map[string]map[string]P{}
	f['o']['i'].x = 4
	f['o']['i'].x += 1
	f['o']['i'].l << 2
	println(f.len)
	f['o'] = map[string]P{}
	f['o']['i'].x = 5
	f['o']['i'].l << 6
	println(f)
	mut single := map[string]P{}
	single['s'].x = 1
	println(single.len)
	mut nums := {
		'a': 1
	}
	mut refs := map[string]&int{}
	for k, mut val in nums {
		refs[k] = unsafe { val }
	}
	unsafe {
		*refs['a'] = 7
	}
	println(nums)
}

// { dg-do run }
// { dg-output-file "late-place-1.out" }
