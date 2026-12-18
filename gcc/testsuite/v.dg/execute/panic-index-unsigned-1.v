// The messages of fixed array and string index panics show an index of a
// 64-bit unsigned type unsigned, as with the official compiler.
module main

fn main() {
	a := [1, 2]!
	i := u64(18446744073709551615)
	println(a[0])
	_ = a[i]
}

// { dg-do run }
// { dg-shouldfail "index" }
// { dg-output "1(\r\n|\n|\r)V panic: fixed array index out of range \\(index: 18446744073709551615, len: 2\\)" }
