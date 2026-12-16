fn main() {
	x := 1
	x = 2 // { dg-error "'x' is immutable" }
	println(x)
}
