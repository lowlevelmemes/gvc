// As with the official compiler, a value of an enum is no integer in the
// value of an enum's field.
@[_allow_multiple_values]
enum Offset {
	start = 100
	plus  = Offset.start + 2 // { dg-error "must be an integer" }
}

fn main() {
	println(int(Offset.plus))
}
