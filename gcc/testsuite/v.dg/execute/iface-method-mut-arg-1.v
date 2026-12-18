// A `mut` argument given to a `mut` interface parameter of a method called
// through an interface refers to the variable, as with the official
// compiler, as for the other calls.
module main

interface Sink {
mut:
	push(x int)
}

struct Recorder {
mut:
	xs []int
}

fn (mut r Recorder) push(x int) {
	r.xs << x
}

interface Gen[T] {
	draw(mut s Sink) T
}

interface Plain {
	draw(mut s Sink) int
}

struct PushOne {}

fn (g PushOne) draw(mut s Sink) int {
	s.push(1)
	return 0
}

fn main() {
	mut r := Recorder{}
	p := Plain(PushOne{})
	p.draw(mut r)
	println(r.xs)
	g := Gen[int](PushOne{})
	g.draw(mut r)
	println(r.xs)
}

// { dg-do run }
// { dg-output-file "iface-method-mut-arg-1.out" }
