// wait() of a fixed array of threads waits for each of them and gives
// what they return, as that of an array of them does.
fn twice(n int) int {
	return n * 2
}

fn ok(n int) !int {
	if n < 0 {
		return error('negative')
	}
	return n
}

fn tick() {
	println('tick')
}

fn main() {
	threads := [spawn twice(1), spawn twice(2), spawn twice(3)]!
	println(threads.wait())
	results := [spawn ok(1), spawn ok(2)]!
	println(results.wait() or { []int{} })
	failing := [spawn ok(1), spawn ok(-2)]!
	println(failing.wait() or { [-1] })
	voids := [spawn tick()]!
	voids.wait()
	mut held := [2]thread string{}
	held[0] = spawn fn () string {
		return 'a'
	}()
	held[1] = spawn fn () string {
		return 'b'
	}()
	println(held.wait())
}

// { dg-output-file "thread-fixed-wait-1.out" }
