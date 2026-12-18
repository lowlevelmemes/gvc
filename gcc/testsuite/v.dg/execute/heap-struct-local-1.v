// The locals of a @[heap] struct live on the heap, as V's documentation
// has it, even a struct far larger than the stack.
module main

@[heap]
struct Large {
mut:
	data  [2 * 1024 * 1024]int
	value int = 42
}

fn make() &Large {
	mut d := Large{}
	d.data[7] = 7
	return &d
}

fn main() {
	mut a := Large{}
	a.data[1] = 1
	b := Large{
		value: 3
	}
	p := make()
	println('${a.data[1]} ${a.value} ${b.value} ${b.data[9]} ${p.data[7]} ${p.value}')
}

// { dg-do run }
// { dg-output-file "heap-struct-local-1.out" }
