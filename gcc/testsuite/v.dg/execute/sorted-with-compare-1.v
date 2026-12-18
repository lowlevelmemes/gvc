// sorted_with_compare sorts a copy, as with the official compiler, and
// sort takes a lambda whose body is an if expression for any element.
module main

struct P {
	x int
	y int
}

fn main() {
	a := [3, 1, 2]
	b := a.sorted_with_compare(fn (x &int, y &int) int {
		return *x - *y
	})
	println(a)
	println(b)
	mut ps := [P{1, 3}, P{0, 5}, P{1, 2}]
	ps.sort(|p, q| if p.x != q.x { p.x < q.x } else { p.y < q.y })
	println(ps.map(it.y))
	s := ps.sorted_with_compare(|p, q| p.y - q.y)
	println(s.map(it.y))
}

// { dg-do run }
// { dg-output "\\\[3, 1, 2\\\](\r\n|\n|\r)\\\[1, 2, 3\\\](\r\n|\n|\r)\\\[5, 2, 3\\\](\r\n|\n|\r)\\\[2, 3, 5\\\]" }
