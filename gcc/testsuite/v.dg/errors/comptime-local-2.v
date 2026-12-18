// Locals whose values are not known at compile time, in `$if`.
const big = 7

fn f() int {
	return 3
}

fn main() {
	mut a := 5
	$if a == 5 { // { dg-error "'a' is mut and may have changed since its definition" }
		println('x')
	}
	a++
	b := f()
	$if b == 3 { // { dg-error "definition of 'b' is unknown at compile time" }
		println('x')
	}
	c := big * 2
	$if c == 14 { // { dg-error "definition of 'c' is unknown at compile time" }
		println('x')
	}
	d := u8(5)
	$if d == 5 { // { dg-error "definition of 'd' is unknown at compile time" }
		println('x')
	}
	mut e := true
	$if e { // { dg-error "cannot evaluate '\\\$if' condition 'e' at compile time" }
		println('x')
	}
	e = false
}
