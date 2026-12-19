// Each element of an array, also of one in a struct or a global, and each
// missing value of a map has locks of its own for its shared fields.
// { dg-do run }
// { dg-output-file "shared-field-array-1.out" }
struct Inner {
mut:
	n int
}

struct Holder {
mut:
	id    int
	inner shared Inner
	seen  shared map[string]int
}

struct Outer {
mut:
	h Holder
	f [2]Holder
}

__global (
	one Holder
)

fn bump(mut h Holder) int {
	lock h.inner {
		h.inner.n += 5
	}
	h.seen['a'] = 3
	return rlock h.inner {
		h.inner.n
	}
}

fn main() {
	mut hs := []Holder{len: 3}
	println(bump(mut hs[0]))
	println(bump(mut hs[1]))
	println(bump(mut hs[0]))
	mut fs := [2]Holder{}
	println(bump(mut fs[1]))
	println(bump(mut fs[0]))
	mut os := []Outer{len: 2}
	println(bump(mut os[1].h))
	println(bump(mut os[1].f[1]))
	println(bump(mut os[0].f[1]))
	mut grid := [][]Holder{len: 2, init: []Holder{len: 2}}
	println(bump(mut grid[1][1]))
	println(bump(mut grid[0][1]))
	m := map[string]Holder{}
	mut z := m['none']
	println(bump(mut z))
	mut z2 := m['none']
	println(bump(mut z2))
	println(bump(mut hs[2]))
	println(bump(mut one))
}
