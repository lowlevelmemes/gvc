// As with the official compiler, freeing a slice, which only borrows the
// storage of another array, leaves it as it is.
fn main() {
	mut owner := [1, 2, 3, 4]
	mut slice := unsafe { owner[1..3] }
	unsafe { slice.free() }
	println(slice)
	slice << 9
	println(slice)
	println(owner)
	mut own := [5, 6]
	unsafe { own.free() }
	println(own.len)
}

// { dg-do run }
// { dg-output-file "slice-free-1.out" }
