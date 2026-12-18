// As with the official compiler, `mut &p` of a reference P for a `mut`
// reference parameter passes P's own storage, which the callee may
// rebind.
module main

@[heap]
struct Client {
mut:
	n int
}

fn rebind(mut c &Client) {
	c.n++
	c = &Client{
		n: 100
	}
}

fn main() {
	mut head := &Client{
		n: 1
	}
	first := head
	rebind(mut &head)
	println('${head.n} ${first.n}')
}

// { dg-do run }
// { dg-output "100 2" }
