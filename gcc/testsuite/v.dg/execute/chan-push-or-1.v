// The or block of a send runs when the channel is closed, as with the
// official compiler, unless the value sent is an option or a result.
module main

fn maybe(ok bool) ?int {
	if ok {
		return 5
	}
	return none
}

fn main() {
	ch := chan int{cap: 10}
	ch <- 1 or { println('not reached') }
	ch <- maybe(false) or { 7 }
	ch.close()
	ch <- 2 or { println('closed') }
	for i in 0 .. 3 {
		ch <- i or {
			println('closed at ${i}')
			break
		}
	}
	println(<-ch or { -1 })
	println(<-ch or { -1 })
	println(<-ch or { -1 })
}

// { dg-do run }
// { dg-output-file "chan-push-or-1.out" }
