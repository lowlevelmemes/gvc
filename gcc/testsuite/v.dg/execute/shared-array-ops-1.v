// { dg-do run }
// { dg-output-file "shared-array-ops-1.out" }
// Single operations on shared arrays need no lock block.

struct Holder {
	list shared []int
}

fn add(shared a []int, n int) {
	for _ in 0 .. n {
		a << 1
	}
}

fn main() {
	shared a := [3, 1, 2]
	a << 4
	a[0]++
	x := a[0]
	println(x)
	n := a.len
	println(n)
	has := 1 in a
	println(has)
	c := a.clone()
	println(c)
	mut h := Holder{}
	lock h.list {
		h.list << [5, 4, 6]
	}
	h.list.sort()
	h.list.delete(0)
	h.list.insert(0, 9)
	h.list.prepend(8)
	last := h.list.pop()
	println(last)
	rlock h.list {
		println(h.list)
	}
	shared count := []int{}
	mut ts := []thread{}
	for _ in 0 .. 4 {
		ts << spawn add(shared count, 500)
	}
	ts.wait()
	total := count.len
	println(total)
}
