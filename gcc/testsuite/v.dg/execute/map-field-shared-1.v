// As V's documentation has it and as with the official compiler, a map
// field starts out as a map of its own, which copies of the struct share.
struct Holder {
mut:
	n int
	m map[string]int
}

struct Outer {
mut:
	inner Holder
}

fn main() {
	mut value := Holder{
		n: 1
	}
	mut before := []Holder{}
	before << value
	value.n++
	value.m['modified'] = 1
	println('${before[0].n} ${before[0].m.len} ${before[0].m}')
	mut o := Outer{}
	dup := o
	o.inner.m['x'] = 2
	println(dup.inner.m)
	other := Holder{}
	println(other.m.len)
}

// { dg-do run }
// { dg-output "1 1 \\{'modified': 1\\}(\r\n|\n|\r)\\{'x': 2\\}(\r\n|\n|\r)0" }
