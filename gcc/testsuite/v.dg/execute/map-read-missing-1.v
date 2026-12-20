// { dg-do run }
// { dg-output-file "map-read-missing-1.out" }
// Reading the value of a key that a map lacks does not add the key, also where
// a method takes a reference to it, while writes to a part of it do.

struct Va {
mut:
	n int
	a []int
}

fn (v &Va) read() int {
	return v.n
}

fn (v &Va) me() &Va {
	return unsafe { v }
}

fn (mut v Va) inc() {
	v.n++
}

fn (v &Va) add(n int) int {
	return v.n + n
}

fn put(mut a []int) int {
	a << 5
	return a.len
}

const cm = {
	'a': Va{
		n: 1
	}
}

fn main() {
	mut m := {
		'a': Va{
			n: 1
		}
	}
	println(m['a'].read())
	println(m['b'].read())
	println(m['c'].me().n)
	println(m['d'].a.map(it + 1))
	match m['e'].n {
		0 { println('zero') }
		else {}
	}
	println(m.len)
	println(cm['b'].read())
	println(cm.len)
	r := m['a'].me()
	m['a'].n = 7
	println(r.n)
	// The argument of a call of such a method is a place of its own.
	mut l := map[string][]int{}
	println(m['b'].add(put(mut l['x'])))
	println(l)
	m['f'].inc()
	m['g'].a << 2
	m['h'].n++
	println(m.keys())
}
