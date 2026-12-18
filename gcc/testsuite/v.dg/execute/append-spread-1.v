// As with the official compiler, `a << ...x` of a value that is no array
// appends it, the elements of an array spread into an array of interfaces
// are converted one by one, and `x? << v` appends to the array that an
// option holds.
interface Value {}

struct Holder {
mut:
	values ?[]Value
}

fn main() {
	count := 8
	mut p := []Value{}
	p << ...7
	p << ...count
	p << ...'IT'
	println(p)
	println(p[0] is int)
	codes := ['A', 'B']
	p << ...codes
	println(p.len)
	mut h := Holder{
		values: []Value{}
	}
	h.values? << ...codes
	println(h.values)
}

// { dg-do run }
// { dg-output-file "append-spread-1.out" }
