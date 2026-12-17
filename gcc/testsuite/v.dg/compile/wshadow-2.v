// -Wshadow itself also reports the shadowings that the official V compiler
// accepts: of constants and functions by parameters, receivers and the
// variables of if guards and for loops, and of the locals around an
// anonymous function by its parameters and locals.
// { dg-options "-Wshadow" }
const limit = 5

fn helper() int {
	return 1
}

fn get() ?int {
	return 3
}

struct S {}

fn (helper S) value(limit int) int { // { dg-warning "declaration of 'helper' shadows a function" }
	// { dg-warning "declaration of 'limit' shadows a constant" "" { target *-*-* } .-1 }
	return limit
}

fn main() {
	if limit := get() { // { dg-warning "declaration of 'limit' shadows a constant" }
		eprintln(limit.str())
	}
	for helper in [1, 2] { // { dg-warning "declaration of 'helper' shadows a function" }
		eprintln(helper.str())
	}
	x := 1
	f := fn (x int) int { // { dg-warning "declaration of 'x' shadows a previous local" }
		return x
	}
	g := fn () int {
		x := 3 // { dg-warning "declaration of 'x' shadows a previous local" }
		return x
	}
	a := [1, 2]
	eprintln(a.map(|x| x * 2).str()) // { dg-warning "declaration of 'x' shadows a previous local" }
	eprintln((f(1) + g() + x + S{}.value(2) + helper()).str())
}
