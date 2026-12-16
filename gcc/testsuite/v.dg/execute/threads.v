import time

fn worker(id int, ch chan int) {
	for i in 0 .. 3 {
		ch <- id * 10 + i
	}
}

fn square(x int) int {
	return x * x
}

struct Counter {
mut:
	n int
}

fn add(shared c Counter, k int) {
	for _ in 0 .. k {
		lock c {
			c.n++
		}
	}
}

fn main() {
	ch := chan int{cap: 10}
	t1 := spawn worker(1, ch)
	t2 := spawn worker(2, ch)
	t1.wait()
	t2.wait()
	mut sum := 0
	for _ in 0 .. 6 {
		sum += <-ch
	}
	println(sum)
	mut threads := []thread int{}
	for i in 1 .. 5 {
		threads << spawn square(i)
	}
	r := threads.wait()
	println(r)
	shared c := Counter{}
	mut ts := []thread{}
	for _ in 0 .. 4 {
		ts << spawn add(shared c, 1000)
	}
	ts.wait()
	rlock c {
		println(c.n)
	}
	// unbuffered channel ping-pong
	ping := chan string{}
	pong := chan string{}
	go fn [ping, pong] () {
		msg := <-ping
		pong <- msg + ' pong'
	}()
	ping <- 'ping'
	println(<-pong)
	// select
	a := chan int{cap: 1}
	b := chan string{cap: 1}
	b <- 'from b'
	select {
		x := <-a {
			println('got a ${x}')
		}
		y := <-b {
			println('got ${y}')
		}
	}
	select {
		x := <-a {
			println('got a ${x}')
		}
		50 * time.millisecond {
			println('timeout')
		}
	}
	// closed channel
	d := chan int{cap: 3}
	d <- 1
	d <- 2
	d.close()
	for {
		v := <-d or { break }
		println(v)
	}
	println(d.closed)
	// thread returning a value with spawn on an anonymous fn
	t := spawn fn (x int) int {
		return x + 1
	}(41)
	println(t.wait())
}

// { dg-do run }
// { dg-output-file "threads.out" }
