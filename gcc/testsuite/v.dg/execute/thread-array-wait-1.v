// An empty handle in an array of threads, as `len:` leaves, gives the zero
// value when the array is waited for, as with the official compiler.
fn work(i int) int {
	return i * 10
}

fn noop() {}

fn main() {
	mut ts := []thread int{len: 2}
	for i in 1 .. 4 {
		ts << spawn work(i)
	}
	println(ts.wait())
	mut vs := []thread{len: 1}
	vs << spawn noop()
	vs.wait()
	println('done')
}

// { dg-do run }
// { dg-output "\\\[0, 0, 10, 20, 30\\\](\r\n|\n|\r)done" }
