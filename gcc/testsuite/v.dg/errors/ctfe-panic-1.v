// A panic during compile-time evaluation is a compilation error.
fn divide(n int) int {
	return 10 / n
}

const invalid = $comptime(divide(0)) // { dg-error "compile-time evaluation failed" }

fn main() {
	println(invalid)
}

// { dg-prune-output "evaluation stopped" }
// { dg-prune-output "division by zero" }
