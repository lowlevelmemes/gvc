// As with the official V compiler, obj.method is a closure over a copy of
// the receiver, but for a mut method that a local only calls, or over a
// reference to it for reference receivers, which is only for unsafe code
// and @[heap] structs; also for the methods of embedded structs and of
// interfaces.
struct Counter {
mut:
	n int
}

fn (mut c Counter) inc(by int) int {
	c.n += by
	return c.n
}

fn (c &Counter) peek() int {
	return c.n
}

@[heap]
struct Big {
	v int
}

fn (b &Big) val() int {
	return b.v
}

struct Base {
	id int
}

fn (b Base) ident() int {
	return b.id
}

struct Derived {
	Base
	name string
}

interface Speaker {
	speak() string
}

struct Dog {}

fn (d Dog) speak() string {
	return 'woof'
}

fn (c Counter) get() int {
	return c.n
}

fn apply(f fn (int) int, x int) int {
	return f(x)
}

fn main() {
	mut d0 := Counter{1}
	g := d0.get
	j := d0.inc
	d0.n = 10
	println(g())
	println(apply(j, 5))
	println(d0.n)
	fs := [d0.get, d0.get]
	println(fs[0]() + fs[1]())
	mut c := Counter{1}
	i := c.inc
	println(i(1))
	println(i(1))
	p := unsafe { c.peek }
	c.n = 42
	println(p())
	b := Big{7}
	bv := b.val
	println(bv())
	d := Derived{Base{5}, 'x'}
	di := d.ident
	println(di())
	s := Speaker(Dog{})
	sp := s.speak
	println(sp())
}

// { dg-do run }
// { dg-output-file "bound-method-1.out" }
