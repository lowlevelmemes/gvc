// Compile-time evaluation runs pure V code: no output, no C functions,
// no mutable globals.  Code that is not reached does not matter.
fn noisy(n int) int {
	if n > 3 {
		println('big')
	}
	return n * 2
}

fn C.getpid() int

fn pid() int {
	return C.getpid()
}

__global counter = 0

fn count() int {
	counter++
	return counter
}

const quiet = $comptime(noisy(2))
const loud = $comptime(noisy(5)) // { dg-error "cannot print" }
const p = $comptime(pid()) // { dg-error "cannot call the C function C.getpid" }
const c = $comptime(count()) // { dg-error "cannot use the global variable counter" }

fn main() {
	println(quiet)
}
