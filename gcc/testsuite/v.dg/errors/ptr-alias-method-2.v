// As with the official compiler, the methods of what an alias of a
// reference refers to are not called through the alias, while its fields
// are read through it.
struct Bar {
	n int
}

type BarHandle = &Bar

fn (b &Bar) only_bar() string {
	return 'only Bar'
}

fn (b Bar) by_value() string {
	return 'by value'
}

fn main() {
	h := BarHandle(&Bar{})
	_ = h.n
	_ = h.only_bar() // { dg-error "has no method" }
	_ = h.by_value() // { dg-error "has no method" }
}
