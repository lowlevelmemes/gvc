// As with the official V compiler, an array literal whose elements are of
// the element type of an array is appended element by element, and one
// whose elements are not is appended as one element.
fn main() {
	mut paths := [][]string{}
	path := ['a', 'b']
	paths << [path]
	paths << path
	paths << ['c']
	mut nums := [1]
	nums << [2, 3]
	println(paths)
	println(nums)
}

// { dg-do run }
// { dg-output-file "push-array-literal-1.out" }
