// As with the official compiler, an overloaded [] may have a mutable
// receiver, which it is also called with where its value receives a
// method call.
struct Rows {
mut:
	calls int
}

fn (mut rows Rows) [] (index int) []int {
	rows.calls++
	return [index, rows.calls]
}

fn main() {
	mut rows := Rows{}
	println(rows[0].last())
	println(rows.calls)
	println(rows[5].last())
	println(rows.calls)
	r := rows[1]
	println(r)
	println(rows.calls)
}

// { dg-output-file "index-mut-recv-1.out" }
