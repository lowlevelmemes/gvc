// As with the official compiler, a function named init or cleanup with
// parameters or a result is an ordinary function, which the program does
// not call by itself at its start or end.
struct Counter {
mut:
	n int
}

fn init(mut c Counter) {
	c.n = 7
}

fn cleanup(c Counter) int {
	return c.n * 2
}

fn main() {
	mut c := Counter{}
	println(c.n)
	init(mut c)
	println(c.n)
	println(cleanup(c))
}

// { dg-output-file "init-with-params-1.out" }
