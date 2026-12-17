// As with the official V compiler, a method with a reference receiver is
// a value only in unsafe code, as its receiver may be on the stack.
struct Counter {
	n int
}

fn (c &Counter) peek() int {
	return c.n
}

fn main() {
	c := Counter{1}
	p := c.peek // { dg-error "method 'Counter.peek' cannot be used as a value outside 'unsafe' blocks" }
	println(p())
}
