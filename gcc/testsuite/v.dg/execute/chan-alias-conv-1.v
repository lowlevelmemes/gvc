// As with the official compiler, a channel of a type under another alias
// is the same channel.
module main

type Byte = u8

fn take(c chan u8) int {
	c <- 7
	return c.cap
}

fn main() {
	c := chan Byte{cap: 3}
	println(take(c))
	println(<-c)
}

// { dg-do run }
// { dg-output "3(\r\n|\n|\r)7" }
