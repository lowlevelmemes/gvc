// A channel global without an initializer is an unbuffered channel, as
// with the official compiler, as a channel field is.
__global ch chan int

fn main() {
	println(ch.cap)
	println(ch.closed)
	ch.close()
	println(ch.closed)
}

// { dg-do run }
// { dg-output "0(\r\n|\n|\r)false(\r\n|\n|\r)true" }
