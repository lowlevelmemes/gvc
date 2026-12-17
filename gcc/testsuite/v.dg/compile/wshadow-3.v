// -Wshadow=local reports only the shadowings of the locals around an
// anonymous function, and -Wshadow=compatible-local only those of the same
// type.
// { dg-options "-Wshadow=compatible-local" }
const limit = 5

fn main() {
	x := 1
	s := 'text'
	f := fn (limit int, s int) int {
		x := 2 // { dg-warning "declaration of 'x' shadows a previous local" }
		return x + limit + s
	}
	eprintln((f(1, 2) + x).str() + s)
}
