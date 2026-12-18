// As with the official compiler, `if mut v := a` on a `mut a ?T`
// parameter refers to the caller's payload, and a generic body guards
// such a parameter also where `!= none` narrows it; other options are
// copied.
module main

struct Point {
mut:
	x int
}

fn push(mut a ?[]int) int {
	n := if mut v := a {
		v << 1
		v.len
	} else {
		-1
	}
	return n
}

fn set_x(mut a ?Point) {
	if mut v := a {
		v.x = 7
	}
}

fn increment[T](mut a ?T) {
	if a != none {
		if mut v := a {
			v++
		}
	}
}

fn main() {
	mut a := ?[]int([0])
	println(push(mut a))
	println(a or { []int{} })
	mut none_a := ?[]int(none)
	println(push(mut none_a))
	mut p := ?Point(Point{1})
	set_x(mut p)
	println((p or { Point{} }).x)
	if mut v := p {
		v.x = 9
	}
	println((p or { Point{} }).x)
	mut i := ?int(41)
	increment(mut i)
	println(i or { 0 })
}

// { dg-do run }
// { dg-output "2(\r\n|\n|\r)\\\[0, 1\\\](\r\n|\n|\r)-1(\r\n|\n|\r)7(\r\n|\n|\r)7(\r\n|\n|\r)42" }
