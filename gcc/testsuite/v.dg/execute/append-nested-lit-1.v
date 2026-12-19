// As with the official compiler, an array literal appended to an array of
// arrays is appended element by element where it is an array of them, as
// deep as one more than the elements, and as one element otherwise; one
// of values appended to an array of a sum without arrays among its
// variants is appended element by element.
type IntStr = int | string

fn main() {
	mut rows := [][]int{}
	rows << [1, 2]
	rows << [[3], [4, 5]]
	rows << [[]]
	println(rows)
	mut cube := [][][]int{}
	cube << [[1]]
	cube << [[[2]], [[3, 4]]]
	cube << [[[]]]
	println(cube)
	mut grid := [][2]int{}
	cell := [1, 2]!
	grid << [cell, cell]
	grid << [3, 4]!
	println(grid)
	mut a := [IntStr(1), 'a']
	a << [3, 4, 'b']
	println(a)
}

// { dg-output-file "append-nested-lit-1.out" }
