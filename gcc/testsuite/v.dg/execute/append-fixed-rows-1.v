// An array of fixed arrays appended to an array of arrays of their
// elements appends copies of them, as arrays.
fn main() {
	fixed_rows := [[1, 2]!, [3, 4]!]
	mut rows := [][]int{}
	rows << fixed_rows
	rows[0][0] = 9
	println(rows)
	println(fixed_rows)
	mut words := [][]string{}
	words << [['a', 'b']!]
	words[0] << 'c'
	println(words)
}

// { dg-output-file "append-fixed-rows-1.out" }
