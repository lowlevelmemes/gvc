// As with the official compiler, a method with a mut receiver taken as a
// value of what a mut parameter refers to changes it, also of a generic
// struct.
struct Counter {
mut:
	n int
}

fn (mut c Counter) bump(by int) {
	c.n += by
}

fn through(mut c Counter) {
	b := c.bump
	b(4)
	b(1)
}

struct Box[T] {
mut:
	item T
}

fn (mut b Box[T]) set(item T) {
	b.item = item
}

fn fill[T](mut b Box[T], item T) {
	setter := b.set
	setter(item)
}

fn main() {
	mut d := Counter{}
	through(mut d)
	println(d.n)
	mut b := Box[int]{}
	fill(mut b, 5)
	println(b.item)
}

// { dg-do run }
// { dg-output "5(\r\n|\n|\r)5" }
