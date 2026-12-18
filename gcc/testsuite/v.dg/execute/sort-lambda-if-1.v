// sort takes a lambda whose body is an if expression for elements that
// have no order of their own, as with the official compiler.
module main

struct P {
	x int
	y int
}

fn main() {
	mut ps := [P{1, 3}, P{0, 5}, P{1, 2}]
	ps.sort(|p, q| if p.x != q.x { p.x < q.x } else { p.y < q.y })
	println(ps.map(it.y))
	s := ps.sorted(|p, q| p.y > q.y)
	println(s.map(it.y))
}

// { dg-do run }
// { dg-output "\\\[5, 2, 3\\\](\r\n|\n|\r)\\\[5, 3, 2\\\]" }
