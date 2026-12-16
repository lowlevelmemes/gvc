// mut parameters are references to values that the function changes in
// place: arrays, interfaces, maps, pointers, structs and their aliases.
fn bump(mut n int) { // { dg-error "mutable arguments are only allowed" }
	n++
}

type Count = int

fn bump2(mut n Count) {
	n++
}

fn main() {
	mut c := Count(1)
	bump2(mut c)
	println(c)
}
