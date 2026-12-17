// As with the official V compiler, a test function of a test file
// propagates options and results, as main does: an error fails the test.
// { dg-options "-fv-test" }
fn half(n int) !int {
	if n % 2 != 0 {
		return error('odd')
	}
	return n / 2
}

fn find(n int) ?int {
	return if n > 0 { n } else { none }
}

fn test_propagate() {
	assert half(8)! == 4
	assert find(3)? == 3
}

// { dg-do run }
