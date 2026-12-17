// By default, -Wshadow reports what the official V compiler always
// reports: a variable of := that has the name of a constant of its module
// or of a function that its module calls by its name alone.  The other
// shadowings, which it accepts, -Wshadow itself reports.
const limit = 5

fn helper() int {
	return 1
}

struct S {}

fn (helper S) value(limit int) int {
	return limit
}

fn get() ?int {
	return 3
}

fn main() {
	limit := 2 // { dg-warning "declaration of 'limit' shadows a constant" }
	helper := 3 // { dg-warning "declaration of 'helper' shadows a function" }
	println := 4 // { dg-warning "declaration of 'println' shadows a function" }
	g := fn (limit int) int {
		return limit
	}
	if limit2 := get() {
		eprintln((limit + helper + println + limit2 + g(1)).str())
	}
	a := [1, 2]
	x := 1
	eprintln(a.map(|x| x * 2).str())
	eprintln(S{}.value(x).str())
	for v in a {
		eprintln(v.str())
	}
}
