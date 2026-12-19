// As with the official compiler, an array literal without `!` cast to a
// fixed array of another length is an array, whose first elements the
// cast takes, with zeros past its end, as for an array in a variable: the
// official compiler reads past the end of a shorter literal.
fn main() {
	from_dyn := [4]u8([u8(5), 6, 7, 8, 9])
	println(from_dyn)
	short := [4]u8([u8(9), 8])
	println(short)
	same := [3]int([1, 2, 3])
	println(same)
}

// { dg-output-file "fixed-lit-cast-1.out" }
