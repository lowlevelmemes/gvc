// As with the official compiler, ++, --, += and -= of a `mut p &N`
// parameter of an integer N change the integer that it refers to.
module main

fn bump(mut a &int) {
	a++
	a += 5
	a--
}

fn shift(mut b &u8) {
	b -= 2
}

fn main() {
	mut a := 1
	bump(mut &a)
	println(a)
	mut b := u8(5)
	shift(mut &b)
	println(b)
}

// { dg-do run }
// { dg-output "6(\r\n|\n|\r)3" }
