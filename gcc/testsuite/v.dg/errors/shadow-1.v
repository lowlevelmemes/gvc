// Variable shadowing is not allowed.
fn main() {
	a := 10
	{
		a := 20 // { dg-error "redefinition of 'a'" }
		println(a)
	}
	println(a)
}
