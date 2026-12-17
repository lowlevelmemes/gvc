// A channel can be closed with an error, which its failed receives get in
// `err` and propagate with ! and ?, as V's documentation has it; a plain
// close gives `channel closed`.
module main

fn worker(ch chan f64) {
	ch <- 1.5
	ch.close(error('worker failed'))
}

fn recv(ch chan f64) !f64 {
	return <-ch!
}

fn main() {
	ch := chan f64{cap: 4}
	worker(ch)
	a := <-ch or { -1.0 }
	println(a)
	z := <-ch or {
		println('or: ${err.msg()}')
		0.0
	}
	println(z)
	println(recv(ch) or { -2.0 })
	recv(ch) or { println('prop: ${err}') }
	ch2 := chan int{}
	ch2.close()
	w := <-ch2 or {
		println('plain: [${err}]')
		7
	}
	println(w)
	println(ch.closed)
	ch3 := chan int{cap: 1}
	ch3 <- 4
	ch3.close(error('e3'))
	println(<-ch3 or { -3 })
	println(<-ch3 or { -4 })
	mut v := 0
	r := ch3.try_pop(mut v)
	println(r)
}

// { dg-do run }
// { dg-output-file "chan-close-err-1.out" }
