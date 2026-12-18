// As with the official compiler, an array that a mut parameter refers to
// is captured without `mut` as a copy of its header, and with `mut` as the
// caller's array; a struct is captured as the caller's either way.
struct Counter {
mut:
	n int
}

fn reader(mut c Counter) fn () int {
	return fn [c] () int {
		return c.n
	}
}

fn snapshot(mut v []int) fn () int {
	return fn [v] () int {
		return v.len
	}
}

fn appender(mut v []int) fn (int) {
	return fn [mut v] (x int) {
		v << x
	}
}

fn main() {
	mut c := Counter{1}
	f := reader(mut c)
	c.n = 5
	println(f())
	mut v := [7]
	s := snapshot(mut v)
	v << 9
	println(s())
	add := appender(mut v)
	add(11)
	println(v)
	println(s())
}

// { dg-do run }
// { dg-output-file "capture-mut-array-1.out" }
