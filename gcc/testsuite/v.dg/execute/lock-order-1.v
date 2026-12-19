// The objects of a lock statement are locked in the order of their
// addresses, so that threads that name them in other orders do not
// deadlock, as with the official compiler.
module main

struct Cell {
mut:
	n u64
}

fn work(shared a Cell, shared b Cell, shared c Cell) {
	for _ in 0 .. 2000 {
		lock a, b; rlock c {
			a.n++
			b.n += c.n
		}
	}
}

fn main() {
	shared x := Cell{}
	shared y := Cell{}
	shared z := Cell{
		n: 1
	}
	t1 := spawn work(shared x, shared y, shared z)
	t2 := spawn work(shared y, shared x, shared z)
	t3 := spawn work(shared z, shared x, shared y)
	t1.wait()
	t2.wait()
	t3.wait()
	rlock x, y, z {
		println(x.n + y.n + z.n > 0)
	}
	println('done')
}

// { dg-output-file "lock-order-1.out" }
