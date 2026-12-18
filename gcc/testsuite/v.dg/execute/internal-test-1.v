// A test file is a program of its own also when it is an internal test
// of another module than main, which it declares.
module internal_test_1

fn twice(n int) int {
	return 2 * n
}

fn test_private_function() {
	assert twice(21) == 42
	println('ran')
}

// { dg-do run }
// { dg-options "-fv-test" }
// { dg-output "ran" }
