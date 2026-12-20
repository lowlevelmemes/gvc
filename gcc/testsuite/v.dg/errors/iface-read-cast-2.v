// { dg-do compile }
// An immutable narrowed value is no interface that could change it, but to read
// from it.

interface Layout {
mut:
	id int
}

interface Widget {
mut:
	id int
}

struct Item {
mut:
	id int
}

fn (w &Widget) read_id() int {
	return w.id
}

fn (mut w Widget) set_id(id int) {
	w.id = id
}

fn read(l Layout) {
	p := l
	if p is Item {
		println(Widget(p).read_id())
		w := Widget(p) // { dg-error "'p' is immutable, declare it with 'mut' to make it mutable" }
		println(w.id)
	}
}

fn main() {
	read(Item{42})
}
