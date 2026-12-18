// A shared variable initialised with a reference to a struct shares a
// copy of the struct, as with the official compiler; typeof does not read
// a shared value, so it needs no lock.
module main

type Topic = string
type Handler[T] = fn (T)

struct Bus[T] {
mut:
	handlers map[string][]Handler[T]
	count    int
}

fn new_bus[T]() &Bus[T] {
	return &Bus[T]{
		count: 10
	}
}

fn (shared b Bus[T]) on(t Topic, h Handler[T]) {
	lock b {
		if t !in b.handlers {
			b.handlers[t] = []Handler[T]{}
		}
		b.handlers[t] << h
		b.count++
	}
}

fn (shared b Bus[T]) emit(t Topic, v T) {
	rlock b {
		for h in b.handlers[t] {
			h(v)
		}
	}
}

struct Point {
mut:
	x int
}

fn main() {
	shared words := new_bus[string]()
	words.on('greet', fn (s string) {
		println('got ${s}')
	})
	words.emit('greet', 'hello')
	shared numbers := new_bus[int]()
	numbers.on('n', fn (n int) {
		println(n * 2)
	})
	numbers.emit('n', 21)
	rlock words {
		println(words.count)
	}
	p := &Point{1}
	shared sp := p
	lock sp {
		sp.x = 5
	}
	println(p.x)
	rlock sp {
		println(sp.x)
	}
	println(typeof(sp).name)
}

// { dg-do run }
// { dg-output-file "shared-ref-1.out" }
