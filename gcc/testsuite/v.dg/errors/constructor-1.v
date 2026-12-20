// { dg-do compile }
// A @[_constructor] function runs before the globals and the V run time are
// initialized.

struct Item {
	n int
}

__global (
	item  = &Item{4}
	items = ['a', 'b']
)

fn helper() int {
	return 5
}

@[_constructor]
fn early() { // { dg-message "a '@\[^\n\]*_constructor\[^\n\]*' function runs before the V run time is initialized" }
	println('x') // { dg-error "code cannot print, as that needs the V run time" }
	_ := item.n // { dg-error "code cannot use the global 'item', whose initial value is set at run time" }
	_ := items.len // { dg-error "code cannot use the global 'items', whose initial value is set at run time" }
	_ := helper() // { dg-error "code cannot call 'helper'" }
}

fn main() {
}
