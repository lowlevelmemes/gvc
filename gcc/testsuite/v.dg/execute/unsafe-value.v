// A block ending in an unsafe block has the value of that block.
fn pick(c bool) int {
	x := if c {
		unsafe { 7 }
	} else {
		8
	}
	return x
}

fn main() {
	println(pick(true))
	println(pick(false))
	y := match 2 {
		2 { unsafe { 'two' } }
		else { 'other' }
	}
	println(y)
}

// { dg-do run }
// { dg-output-file "unsafe-value.out" }
