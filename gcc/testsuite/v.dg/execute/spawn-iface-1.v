// As with the official compiler, spawn takes a call of a method of an
// interface, which the thread calls on the value.
interface Task {
	run(n int) int
}

struct Double {}

fn (d Double) run(n int) int {
	return n * 2
}

struct Square {
	k int
}

fn (s Square) run(n int) int {
	return n * n + s.k
}

fn main() {
	a := Task(Double{})
	b := Task(Square{1})
	ta := spawn a.run(5)
	tb := spawn b.run(5)
	println(ta.wait())
	println(tb.wait())
}

// { dg-output-file "spawn-iface-1.out" }
