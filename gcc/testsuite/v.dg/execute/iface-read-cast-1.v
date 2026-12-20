// { dg-do run }
// { dg-output-file "iface-read-cast-1.out" }
// A narrowed value is cast to another interface to call a method that reads it,
// and what an assertion says of a variable lets code change what it holds.

interface Layout {
mut:
	id int
}

interface Widget {
mut:
	id   int
	name string
}

struct Item {
mut:
	id   int
	name string
}

fn (w &Widget) read_id() int {
	return w.id
}

fn (w Widget) read_name() string {
	return w.name
}

fn read(l Layout) string {
	p := l
	if p is Item {
		return '${Widget(p).read_id()} ${(Widget(p)).read_name()}'
	}
	return ''
}

interface Counts {
mut:
	inc() int
}

struct Counter {
mut:
	n int
}

fn (mut c Counter) inc() int {
	c.n++
	return c.n
}

fn main() {
	println(read(Item{42, 'item'}))
	mut c := Counts(Counter{1})
	assert c is Counter
	println(c.inc())
	mut d := Counts(Counter{5})
	if d !is Counter {
		return
	}
	println(d.inc())
}
