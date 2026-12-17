// As with the official V compiler, the variables of for loops, of if
// guards, and those that := declares several at a time, may not have the
// names of the locals around them, and a for variable may not have the
// name of a constant of its module.
const limit = 5

fn pair() (int, int) {
	return 1, 2
}

fn get() ?int {
	return 3
}

fn f(i int) {
	for i in 0 .. 2 { // { dg-error "redefinition of 'i'" }
		println(i)
	}
}

fn main() {
	a := 0
	{
		a, b := pair() // { dg-error "redefinition of 'a'" }
		println(b)
	}
	k := 5
	m := {
		'x': 1
	}
	for k, v in m { // { dg-error "redefinition of 'k'" }
		println(v)
	}
	for limit in [1, 2] { // { dg-error "declaration of 'limit' shadows a constant" }
		println(limit)
	}
	if a := get() { // { dg-error "redefinition of 'a'" }
		println(a)
	}
	for k := 0; k < 2; k++ { // { dg-error "redefinition of 'k'" }
		println(k)
	}
	f(1)
	println(a + k)
}
