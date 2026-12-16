// Run-time values are not available during compilation.
fn add_one(value int) int {
	return $comptime(value + 1) // { dg-error "'value' is a run-time value" }
}

fn main() {
	x := 7
	println($comptime(x + 1)) // { dg-error "'x' is a run-time value" }
	println(add_one(x))
}

// { dg-prune-output "move the" }
