// { dg-output-file "neg-literal-method-1.out" }
// A negative number literal before a selector is the receiver.
fn main() {
	println(-123.66.str())
	println(-5.str())
	x := 7
	println(-x)
	println(-2 * 3)
}
