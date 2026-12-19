// `x or { ... } << v` of an option that a variable or a field holds,
// whose block exits, appends to the array that the option holds in
// place, as `x? << v` does.

struct Holder {
mut:
	names ?[]string
}

fn fill(mut h Holder, n int) ![]string {
	h.names or { return error('none') } << 'a'.repeat(n)
	names := h.names or { return error('none') }
	h.names or { return error('none') } << 'b'.repeat(n)
	return names
}

fn main() {
	mut h := Holder{
		names: []string{cap: 4}
	}
	names := fill(mut h, 2) or { panic(err) }
	println(names)
	println(h.names)
	mut empty := Holder{}
	fill(mut empty, 1) or { println('failed: ${err}') }
	println(empty.names)
	mut local := ?[]int([1])
	for i in 0 .. 3 {
		local or { break } << i
	}
	println(local)
}

// { dg-output-file "option-or-append-1.out" }
