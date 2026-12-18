// As V's documentation has it, an @[unsafe] method implements only an
// @[unsafe] method of an interface, which is called only in unsafe code.
module main

interface SafeR {
	read() int
}

interface UnsafeR {
	@[unsafe]
	read() int
}

struct Ur {}

@[unsafe]
fn (u Ur) read() int {
	return 1
}

struct Sr {}

fn (s Sr) read() int {
	return 2
}

fn main() {
	a := SafeR(Ur{}) // { dg-error "'Ur' does not implement interface 'SafeR': method .read. is @\\\[unsafe\\\], but that of the interface is not" }
	println(a.read())
	b := UnsafeR(Sr{})
	println(b.read()) // { dg-error "method 'UnsafeR.read' must be called from an 'unsafe' block" }
	c := UnsafeR(Ur{})
	println(unsafe { c.read() })
}
