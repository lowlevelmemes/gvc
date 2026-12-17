// A method with a shared receiver is called on a shared variable, which it
// takes, directly and with spawn.
struct Counter {
mut:
	n int
}

fn (shared c Counter) inc() {
	lock c {
		c.n++
	}
}

fn bump(shared c Counter) {
	lock c {
		c.n += 2
	}
}

fn main() {
	shared c := Counter{}
	c.inc()
	bump(shared c)
	t := spawn c.inc()
	t.wait()
	rlock c {
		println(c.n)
	}
}

// { dg-do run }
// { dg-output-file "shared-method.out" }
