// A select pushes to an unbuffered channel only when a receiver is
// waiting, and try_push likewise.
import time

fn main() {
	ch := chan int{}
	select {
		ch <- 1 {
			println('pushed without a receiver')
		}
		else {
			println('no receiver')
		}
	}
	println(ch.try_push(2))
	t := spawn fn (ch chan int) int {
		return <-ch
	}(ch)
	time.sleep(50 * time.millisecond)
	select {
		ch <- 3 {
			println('pushed to the receiver')
		}
		1000 * time.millisecond {
			println('timeout')
		}
	}
	println(t.wait())
	t2 := spawn fn (ch chan int) int {
		return <-ch
	}(ch)
	time.sleep(50 * time.millisecond)
	println(ch.try_push(4))
	println(t2.wait())
	// Two selects meet on an unbuffered channel.
	t3 := spawn fn (ch chan int) int {
		mut got := 0
		select {
			x := <-ch {
				got = x
			}
		}
		return got
	}(ch)
	select {
		ch <- 5 {}
	}
	println(t3.wait())
}

// { dg-output-file "select-unbuffered-1.out" }
