// As V's documentation has it, a thread whose handle is discarded releases
// what its function returns: with the method drop() of its type, or else
// those of its parts.
import time

struct Sig {
	name string
	done chan string
}

fn (mut s Sig) drop() {
	s.done <- s.name
}

struct Outer {
	inner Sig
	list  []Sig
	fixed [2]Sig
	opt   ?Sig
}

fn (mut o Outer) drop() {
	o.inner.done <- 'outer'
}

type Either = Sig | int

fn one(done chan string) Sig {
	return Sig{'one', done}
}

fn outer(done chan string) Outer {
	return Outer{
		inner: Sig{'inner', done}
		list:  [Sig{'l1', done}, Sig{'l2', done}]
		fixed: [Sig{'f1', done}, Sig{'f2', done}]!
		opt:   Sig{'opt', done}
	}
}

fn opt(done chan string) ?Sig {
	return Sig{'option', done}
}

fn res(done chan string) !Sig {
	return Sig{'result', done}
}

fn either(done chan string) Either {
	return Sig{'either', done}
}

fn nested(done chan string) thread Sig {
	return spawn one(done)
}

fn refs(done chan string) &Sig {
	return &Sig{'reference', done}
}

// take waits for N releases, and gives their names in order.
fn take(done chan string, n int) []string {
	mut got := []string{}
	for _ in 0 .. n {
		got << <-done
	}
	got.sort()
	return got
}

fn parts(done chan string) ([]Sig, map[string]Sig, int) {
	return [Sig{'p1', done}, Sig{'p2', done}], {
		'k': Sig{'p3', done}
	}, 1
}

struct Plain {
	a Sig
	b [2]Sig
	c ?Sig
	d ?Sig
}

fn plain(done chan string) Plain {
	return Plain{
		a: Sig{'a', done}
		b: [Sig{'b1', done}, Sig{'b2', done}]!
		c: Sig{'c', done}
		d: none
	}
}

fn main() {
	done := chan string{cap: 20}
	spawn one(done)
	println(take(done, 1))
	// Only the drop() of the struct itself.
	spawn outer(done)
	println(take(done, 1))
	spawn opt(done)
	println(take(done, 1))
	spawn res(done)
	println(take(done, 1))
	spawn either(done)
	println(take(done, 1))
	spawn nested(done)
	println(take(done, 1))
	spawn parts(done)
	println(take(done, 3))
	spawn plain(done)
	println(take(done, 4))
	_ = [spawn one(done)]
	println(take(done, 1))
	_ := (spawn one(done)) == (spawn one(done))
	println(take(done, 2))
	// What a kept handle gives, and what a reference refers to, stay.
	t := spawn one(done)
	r := t.wait()
	println(r.name)
	u := spawn refs(done)
	println(u.wait().name)
	spawn refs(done)
	select {
		s := <-done {
			println('released ${s}')
		}
		200 * time.millisecond {
			println('nothing else')
		}
	}
}

// { dg-output-file "spawn-drop-1.out" }
