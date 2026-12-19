// Fixed arrays of channels, also nested, are types of their own, not the
// literal `[3]` followed by a channel.
import sync

struct Holder {
	chans [2]chan int
}

fn main() {
	a := [3]chan int{}
	println(typeof(a).name)
	b := [2][2]chan string{}
	println(typeof(b).name)
	c := [2]chan &int{}
	println(typeof(c).name)
	println(typeof(Holder{}.chans).name)
	println(a.len + b.len + c.len)
	mut m := sync.new_mutex()
	m.lock()
	m.unlock()
}

// { dg-output-file "chan-fixed-type-1.out" }
