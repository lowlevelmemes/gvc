fn main() {
	mut s := 'hello'
	s[0] = `H` // { dg-error "V strings are immutable" }
	println(s)
}
