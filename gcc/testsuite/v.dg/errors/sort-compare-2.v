// By default, a function comparing references to another type cannot
// sort an array: it would read the elements as that type.
fn main() {
	mut a := [1, 2]
	a.sort_with_compare(fn (sa &string, sb &string) int { // { dg-error "cannot compare the elements of an array of 'int'" }
		return (*sa).len - (*sb).len
	})
	a.sort_with_compare(fn (x &int, y &int) int {
		return *x - *y
	})
}
