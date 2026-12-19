// As with the official compiler, an array that a reference in parentheses
// refers to is appended to with `<<`.
fn base(mut values []int) &[]int {
	return &values
}

fn main() {
	mut values := [1, 2, 3]
	mut p := &values
	(*p) << 4
	*p << 5
	(*base(mut values)) << 6
	println(values)
}

// { dg-output-file "paren-deref-push-1.out" }
