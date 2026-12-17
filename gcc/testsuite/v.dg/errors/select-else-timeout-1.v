// As in the official compiler, a select has a timeout or else, not both.
import time

fn main() {
	ch := chan int{}
	select {
		x := <-ch {
			println(x)
		}
		10 * time.millisecond {
			println('timeout')
		}
		else { // { dg-error "a timeout and 'else' are mutually exclusive 'select' branches" }
			println('else')
		}
	}
}
