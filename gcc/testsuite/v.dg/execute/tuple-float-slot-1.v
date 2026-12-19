// As with the official compiler, where the branches of an if or a match
// give several values and one gives a float literal in a place where
// another gives an integer literal, the values in that place are f64.
fn main() {
	for flag in [true, false] {
		a, b := match flag {
			true { 1, 0 }
			else { 1.5, 0 }
		}
		println('${a} ${b} ${typeof(a).name} ${typeof(b).name}')
		c, d := if flag { -2.5, 'x' } else { 3, 'y' }
		println('${c} ${d} ${typeof(c).name}')
	}
}

// { dg-output-file "tuple-float-slot-1.out" }
