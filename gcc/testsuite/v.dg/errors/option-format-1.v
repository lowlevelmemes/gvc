// As with the official compiler, an option takes only a width as its
// format in an interpolation: no type of format and no precision.
fn main() {
	a := ?int(5)
	c := ?f64(1.5)
	println('${a:d}') // { dg-error "illegal format specifier 'd' for type '\\?int'" }
	println('${c:.2f}') // { dg-error "precision specification only valid for floating-point types" }
	println('${a:3}|')
}
