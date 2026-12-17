// As in C, and as with the official V compiler, the locals of a translated
// file may have the names of globals.
@[translated]
module main

__global counter = int(5)

fn get() ?int {
	return 3
}

fn f(counter int) int {
	return counter
}

fn g() int {
	if counter := get() {
		return counter
	}
	return 0
}

fn main() {
	println(f(1) + g() + counter)
}
