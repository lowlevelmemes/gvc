// A failed assertion during compile-time evaluation is a compilation error.
fn validate() {
	mut total := 0
	for i in 0 .. 4 {
		total += i
	}
	assert total == 7
}

$comptime(validate()) // { dg-error "compile-time evaluation failed" }

fn main() {}

// { dg-prune-output "evaluation stopped" }
// { dg-prune-output "FAIL: fn main.validate" }
// { dg-prune-output "value:" }
// { dg-prune-output "V panic" }
