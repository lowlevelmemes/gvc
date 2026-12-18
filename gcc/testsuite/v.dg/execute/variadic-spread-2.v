// As with the official compiler, an array decomposed into a variadic
// function whose last fixed parameter has no argument supplies it from its
// first element, and the rest of its elements to the variadic part.
fn head_tail(head string, tail ...string) string {
	return '${head}|${tail.join(',')}'
}

fn two_head(a int, b int, rest ...int) string {
	return '${a} ${b} ${rest}'
}

fn fwd(args ...string) string {
	return head_tail(...args)
}

fn main() {
	println(fwd('a'))
	println(fwd('a', 'b', 'c'))
	n := [1, 2, 3, 4]
	println(two_head(9, ...n))
}

// { dg-do run }
// { dg-output-file "variadic-spread-2.out" }
