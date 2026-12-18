// `&x` of a local that a smart cast narrows is the address of what it holds,
// also of a local on the heap, as one whose address leaves the function,
// as with the official compiler.
module main

type Value = int | string

fn local_addr(v Value) &string {
	val := v
	if val is string {
		return &val
	}
	return unsafe { nil }
}

fn guard_addr(m map[string]Value) &string {
	if val := m['a'] {
		if val is string {
			return &val
		}
	}
	return unsafe { nil }
}

fn main() {
	p := local_addr(Value('x'))
	println(*p)
	q := guard_addr({
		'a': Value('y')
	})
	println(*q)
}

// { dg-do run }
// { dg-output-file "smartcast-heap-addr-1.out" }
