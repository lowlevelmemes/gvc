// As with the official compiler, get() of arrays is a private method of
// builtin, which only tests may call.
fn main() {
	a := [12.5, 6.5]
	println(a.get(1) or { 0.0 }) // { dg-error "method ...f64.get. is private" }
}
