// As with the official compiler, a method with a mut receiver taken as a
// value of a local variable, or of a field of one, changes it.
struct Counter {
mut:
	n int
}

struct Outer {
mut:
	c Counter
}

fn (mut c Counter) bump(by int) {
	c.n += by
}

fn main() {
	mut c := Counter{}
	bump := c.bump
	bump(2)
	bump(3)
	println(c.n)
	mut d := Counter{}
	b2 := unsafe { d.bump }
	b2(3)
	println(d.n)
	mut o := Outer{}
	b3 := o.c.bump
	b3(5)
	println(o.c.n)
}

// { dg-do run }
// { dg-output "5(\r\n|\n|\r)3(\r\n|\n|\r)5" }
