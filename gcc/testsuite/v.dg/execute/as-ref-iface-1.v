// `i as &Other` of an interface value is a reference to it as a value of
// the other interface, which panics if what it holds does not implement
// it.
module main

interface Closer {
mut:
	close() string
}

interface Querier {
mut:
	query(q string) string
}

struct Conn {
	tag string
}

fn (mut c Conn) query(q string) string {
	return '${c.tag}:${q}'
}

fn (mut c Conn) close() string {
	return 'closed ${c.tag}'
}

fn take(p &Closer) string {
	mut c := unsafe { p }
	return c.close()
}

fn main() {
	q := Querier(Conn{'pg'})
	println(take(q as &Closer))
}

// { dg-do run }
// { dg-output "closed pg" }
