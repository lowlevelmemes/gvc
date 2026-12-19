// The official compiler calls the `mut` methods that a reflection loop gives on
// immutable values too.
struct Counter {
mut:
	n int
}

fn (mut c Counter) one() int {
	c.n++
	return c.n
}

fn call[T](v T) {
	$for m in T.methods {
		println(v.$method())
		println(v.$method())
	}
	println(v.n)
}

fn main() {
	c := Counter{}
	$for m in Counter.methods {
		println(c.$method())
	}
	println(c.n)
	call(c)
	println(c.n)
}

// { dg-do run }
// { dg-options "-fv-strictly-conforming" }

// { dg-output-file "strict-reflect-mut-1.out" }
