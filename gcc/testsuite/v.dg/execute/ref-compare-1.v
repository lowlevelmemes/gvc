// As with the official compiler, references to structs compare what they
// refer to nil safely, and compare as addresses when taken with `&` or
// when they are immutable reference parameters of function literals, but
// for those of struct literals, which compare what they refer to.
struct Data {
	a int
}

struct Holder {
mut:
	buf Data
	ref &Data = unsafe { nil }
}

fn main() {
	p := &Data{1}
	q := &Data{1}
	n := unsafe { &Data(nil) }
	m := unsafe { &Data(nil) }
	println(p == q)
	println(p == &Data{1})
	println(p != n)
	println(n != p)
	println(n == m)
	mut t := Holder{}
	println(t.ref != &t.buf)
	t.ref = &t.buf
	println(t.ref == &t.buf)
	other := Data{}
	println(&other != &t.buf)
	same := fn (x &Data, y &Data) bool {
		return x == y
	}
	a := Data{}
	b := Data{}
	println(same(a, b))
	println(same(a, a))
}

// { dg-do run }
// { dg-output "true(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)false(\r\n|\n|\r)true" }
