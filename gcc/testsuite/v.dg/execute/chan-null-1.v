// The channel of a key that a map does not have is none: using it panics.
// { dg-do run }
// { dg-output-file "chan-null-1.out" }

fn check(name string, f fn ()) {
	defer {
		if msg := recover() {
			println('${name}: ${msg}')
		}
	}
	f()
	println('${name}: no panic')
}

fn main() {
	check('push', fn () {
		m := map[string]chan int{}
		m['x'] <- 1
	})
	check('pop', fn () {
		m := map[string]chan int{}
		println(<-m['x'])
	})
	check('close', fn () {
		m := map[string]chan int{}
		m['x'].close()
	})
}
