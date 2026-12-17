// Mutable arguments are only of what may be changed in place: not of
// options of numbers.
module main

fn set(mut a ?int, v int) { // { dg-error "mutable arguments are only allowed" }
	a = v
}
