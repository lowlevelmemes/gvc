// { dg-do compile }
// A generic function calls free() only where its type has it.

struct Plain {
	a []int
}

struct Own {
	id int
}

fn (o &Own) free() {
}

fn release[T](x T) {
	unsafe { x.free() } // { dg-error "has no method 'free'" }
}

fn main() {
	release(Own{1})
	release(Plain{})
}
