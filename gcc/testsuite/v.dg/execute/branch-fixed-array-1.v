// As with the official compiler, a fixed array given by a branch of an if
// or of a match where an array of its elements is expected is a copy of
// its elements, as where it is assigned, also as the payload of an option.
fn pick(ok bool) []int {
	a := [1, 2]!
	b := [3, 4, 5]!
	return if ok { a } else { b }
}

fn fixed(ok bool) ?[2]int {
	if ok {
		return [6, 7]!
	}
	return none
}

fn pick_option(ok bool) ?[]int {
	x := fixed(true)
	y := fixed(false)
	return if ok { x } else { y }
}

fn main() {
	println(pick(true))
	println(pick(false))
	c := [7, 8]!
	n := 2
	mut d := []int{}
	d = match n {
		1 { [9]! }
		else { c }
	}
	d << 10
	println(d)
	println(c)
	println(pick_option(true) or { [0] })
	println(pick_option(false) or { [0] })
}

// { dg-output-file "branch-fixed-array-1.out" }
