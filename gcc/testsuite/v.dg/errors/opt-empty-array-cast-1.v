// As with the official compiler, a cast to an option of an array does not
// give an empty array literal its type, unlike other casts and contexts.
fn main() {
	a := []int([])
	b := ?map[string]int({})
	c := ?[]int([]) // { dg-error "cannot infer the type of an empty array" }
	println(a)
	println(b)
	println(c)
}
