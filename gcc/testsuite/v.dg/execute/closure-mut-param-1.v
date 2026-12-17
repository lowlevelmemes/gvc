// As V's documentation has it, capturing a `mut` parameter preserves its
// reference to the caller's value, in nested closures too, whereas other
// variables are copied.
module main

struct Counter {
mut:
	calls int
}

fn bump(mut c Counter) int {
	inc := fn [mut c] () {
		c.calls++
	}
	inc()
	read := fn [c] () int {
		return c.calls
	}
	c.calls += 10
	nested := fn [mut c] () {
		again := fn [mut c] () {
			c.calls += 100
		}
		again()
	}
	nested()
	return read()
}

fn (mut c Counter) twice() {
	f := fn [mut c] () {
		c.calls *= 2
	}
	f()
}

fn append(mut a []int) {
	f := fn [mut a] () {
		a << 4
		a[0] = 9
	}
	f()
}

fn main() {
	mut c := Counter{}
	println(bump(mut c))
	println(c.calls)
	c.twice()
	println(c.calls)
	mut a := [1, 2, 3]
	append(mut a)
	println(a)
	mut n := 1
	local := fn [mut n] () int {
		n++
		return n
	}
	println(local())
	println(n)
}

// { dg-do run }
// { dg-output-file "closure-mut-param-1.out" }
