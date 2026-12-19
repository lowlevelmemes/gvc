// A select statement takes a zero value from a closed channel, a select
// expression counts the channel as closed, and with else, closed channels
// are skipped even when they hold values.
import time

fn main() {
	a := chan int{}
	b := chan int{cap: 2}
	b <- 7
	b.close()
	select {
		x := <-a {
			println('a ${x}')
		}
		y := <-b {
			println('b ${y}')
		}
	}
	select {
		x := <-a {
			println('a ${x}')
		}
		y := <-b {
			println('b closed ${y}')
		}
	}
	select {
		x := <-a {
			println('a ${x}')
		}
		y := <-b {
			println('b closed timed ${y}')
		}
		50 * time.millisecond {
			println('timeout')
		}
	}
	select {
		x := <-a {
			println('a ${x}')
		}
		y := <-b {
			println('b closed else ${y}')
		}
		else {
			println('else')
		}
	}
	r1 := select {
		x := <-a {
			println('a ${x}')
		}
		y := <-b {
			println('r1 b ${y}')
		}
		20 * time.millisecond {
			println('r1 timeout')
		}
	}
	println('r1=${r1}')
	r2 := select {
		y := <-b {
			println('r2 b ${y}')
		}
	}
	println('r2=${r2}')
	mut d := 5
	select {
		d = <-b {
			println('assign d=${d}')
		}
	}
	// A push to a closed channel is not done, and no branch runs.
	select {
		b <- 3 {
			println('pushed to closed')
		}
		20 * time.millisecond {
			println('push timeout')
		}
	}
	println('after push')
	// else skips a closed channel that holds a value; a receive takes it.
	c := chan int{cap: 1}
	c <- 4
	c.close()
	select {
		y := <-c {
			println('c ${y}')
		}
		else {
			println('c else')
		}
	}
	r3 := select {
		y := <-c {
			println('r3 c ${y}')
		}
		else {
			println('r3 else')
		}
	}
	println('r3=${r3}')
	v := <-c or { -1 }
	println('v=${v}')
}

// { dg-output-file "select-closed-1.out" }
