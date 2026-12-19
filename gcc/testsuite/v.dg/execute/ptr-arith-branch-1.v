// As with the official compiler, what is added to a pointer, or taken
// from it, is an integer, also an if or a match whose branches give
// integer literals.
fn main() {
	values := [3, 4, 5]!
	for flag in [true, false] {
		x := unsafe { *(&values[0] + (if flag { 1 } else { 2 })) }
		println(x)
		y := unsafe { *(&values[2] - (match flag {
			true { 1 }
			else { 2 }
		})) }
		println(y)
	}
	p := unsafe { &values[2] }
	q := unsafe { &values[0] }
	println(unsafe { p - q })
}

// { dg-output-file "ptr-arith-branch-1.out" }
