// What a branch that leaves the function assigns to a variable does not count
// afterwards.
// { dg-do run }
// { dg-output-file "alias-branch-1.out" }

struct Box {
mut:
	e []int
}

fn set(c bool, rhs Box, mut b Box) {
	if c {
		b = rhs
		return
	}
	b.e[0] = 7
}

fn fill(c int, rhs Box) Box {
	mut b := Box{[1, 2]}
	match c {
		0 {
			b = rhs
			return b
		}
		else {}
	}
	b.e[1] = 9
	return b
}

fn main() {
	r := Box{[5, 6]}
	mut b := Box{[3, 4]}
	set(false, r, mut b)
	println(b)
	set(true, r, mut b)
	println(b)
	println(fill(0, r))
	println(fill(1, r))
	println(r)
}
