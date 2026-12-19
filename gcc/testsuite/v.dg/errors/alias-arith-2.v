// Arithmetic on an alias and another type has not the alias's methods.
// { dg-do compile }
type Meters = int

fn (m Meters) double() Meters {
	return m * 2
}

fn main() {
	a := Meters(3)
	i := 2
	println((a + a).double())
	println((a * 2).double()) // { dg-error "" }
	println((a + i).double()) // { dg-error "" }
	x := a ** 2
	println(x.double()) // { dg-error "" }
}
