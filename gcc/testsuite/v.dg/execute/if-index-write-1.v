// An `if` that gives mutable arrays or maps gives one that is as mutable
// as they are, which an index into it changes.
fn main() {
	mut a := [1, 2, 3]
	mut b := [4, 5, 6]
	c := true
	(if c { a } else { b })[0] = 999
	(if !c { a } else { b })[1] += 1
	println(a)
	println(b)
	mut m1 := {
		'k': 1
	}
	mut m2 := map[string]int{}
	(if c { m2 } else { m1 })['k'] = 7
	println(m1)
	println(m2)
}

// { dg-output-file "if-index-write-1.out" }
