// As with the official compiler, a function literal in parentheses given
// to map() and the like is that function, called with each element.
fn main() {
	indices := [1, 2]
	println(indices.map((fn (it int) int {
		return it + 3
	})))
	println(indices.filter((fn (x int) bool {
		return x > 1
	})))
	println(indices.any((fn (x int) bool {
		return x == 2
	})))
}

// { dg-output-file "map-paren-fn-lit-1.out" }
