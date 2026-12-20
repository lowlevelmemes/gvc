// A struct marked with @[noinit] is made only by the module that declares it,
// also through an alias, a reference or a type parameter, and so is one that
// its module keeps private.
// { dg-do compile }

import os
import sync
import time

type MyPipe = os.Pipe

struct Holder {
	p os.Pipe
}

fn make[T]() T {
	return T{} // { dg-error "struct 'os.Pipe' is declared with a '@.noinit.' attribute, so it cannot be initialized with 'os.Pipe{}'" }
}

fn main() {
	a := os.Pipe{} // { dg-error "struct 'os.Pipe' is declared with a '@.noinit.' attribute" }
	b := os.Pipe{ // { dg-error "struct 'os.Pipe' is declared with a '@.noinit.' attribute" }
		read_fd: 5
	}
	c := &os.Pipe{} // { dg-error "is declared with a '@.noinit.' attribute" }
	d := MyPipe{} // { dg-error "struct 'MyPipe' is declared with a '@.noinit.' attribute" }
	e := sync.ThreadLocalStorage[int]{} // { dg-error "declared as private to module 'sync', so it cannot be used inside module 'main'" }
	f := time.DateTimeParser{} // { dg-error "struct 'time.DateTimeParser' was declared as private to module 'time'" }
	g := make[os.Pipe]()
	h := os.Pipe{ // { dg-error "struct 'os.Pipe' is declared with a '@.noinit.' attribute" }
		...a
		read_fd: 7
	}
	println(Holder{}.p.read_fd) // Not a literal of it.
	println([a.read_fd, b.read_fd, c.read_fd, d.read_fd, g.read_fd, h.read_fd])
	_ = e
	_ = f
}
