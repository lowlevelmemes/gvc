// A method value with a `mut` receiver given directly as an argument
// refers to its variable, as with the official compiler, and so do the
// other method values of that variable; one first stored in a local that
// is passed on refers to a copy.
module main

struct Counter {
mut:
	count int
}

fn (mut c Counter) visit(s string) bool {
	c.count++
	return s.len > 0
}

fn walk(items []string, cb fn (string) bool) {
	for it in items {
		cb(it)
	}
}

fn with_param(mut c Counter) {
	walk(['p'], c.visit)
}

fn main() {
	mut a := Counter{}
	walk(['a', 'b'], a.visit)
	println('a ${a.count}')
	with_param(mut a)
	println('a ${a.count}')
	f := a.visit
	walk(['x'], f)
	println('a ${a.count}')
	mut b := Counter{}
	g := b.visit
	walk(['x'], g)
	println('b ${b.count}')
	mut c := Counter{}
	h := c.visit
	c.count = 10
	walk(['x'], h)
	println('c ${c.count}')
}

// { dg-do run }
// { dg-output-file "mut-method-value-4.out" }
