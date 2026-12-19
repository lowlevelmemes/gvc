// As with the official compiler, a reference to a variant gives the sum the
// value that it refers to.
module main

type Val = []Val | int | string

fn main() {
	mut m := map[string]Val{}
	m['a'] = Val([]Val{})
	unsafe {
		arr := &(m['a'] as []Val)
		arr << Val(1)
		arr << Val('x')
		m['a'] = arr
	}
	println(m)
}

// { dg-output-file "sum-from-ref-1.out" }
