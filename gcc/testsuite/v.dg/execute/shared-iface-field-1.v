// { dg-do run }
// { dg-output-file "shared-iface-field-1.out" }

interface Fooer {
	foo() string
}

struct Holder {
pub mut:
	fooer shared Fooer
}

struct Impl {
mut:
	num int
}

fn (m Impl) foo() string {
	return 'num ${m.num}'
}

fn bump(shared x Impl, ready chan bool, proceed chan bool, done chan bool) {
	ready <- true
	_ := <-proceed
	lock x {
		x.num++
	}
	done <- true
}

fn main() {
	// A shared interface made of another shared value refers to it and
	// takes its lock.
	shared imp := Impl{
		num: 6
	}
	h := Holder{
		fooer: imp
	}
	lock h.fooer {
		println(h.fooer.foo())
	}
	ready := chan bool{}
	proceed := chan bool{}
	done := chan bool{cap: 1}
	t := spawn bump(shared imp, ready, proceed, done)
	_ := <-ready
	lock h.fooer {
		proceed <- true
		// The other thread waits for the lock.
		println(done.len)
		println(h.fooer.foo())
	}
	_ := <-done
	t.wait()
	lock h.fooer {
		println(h.fooer.foo())
	}
	rlock imp {
		println(imp.num)
	}
}
