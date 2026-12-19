// As V's documentation has it, appending to a slice detaches it from the
// array that it was taken from, also where its length was cut in unsafe
// code and its capacity has room: the array is left as it was.
fn main() {
	mut original := [i64(10), 20, 30, 40]
	mut view := unsafe { original[1..4] }
	unsafe {
		view.len = 1
	}
	println(view.cap > view.len)
	println(view.flags.has(.is_slice))
	view << 99
	println(view)
	println(original)
	println(view.flags.has(.is_slice))
	mut other := unsafe { original[0..3] }
	unsafe {
		other.len = 1
	}
	other << [i64(7), 8]
	println(other)
	other.insert(0, i64(5))
	println(other)
	println(original)
}

// { dg-output-file "slice-push-detach-1.out" }
