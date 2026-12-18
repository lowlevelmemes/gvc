// typeof() of a reference to a sum, read once, is the name of the variant
// that the sum holds, or `unknown Sum` for nil, as with the official
// compiler.
module main

type Payload = int | string

fn make(mut calls []int) &Payload {
	calls[0]++
	return &Payload('payload')
}

fn main() {
	mut calls := [0]
	name := unsafe { typeof(make(mut calls)) }
	println('${name} ${calls[0]}')
	n := unsafe { &Payload(nil) }
	println(unsafe { typeof(n) })
	p := &Payload(5)
	println(unsafe { typeof(p) })
}

// { dg-do run }
// { dg-output-file "typeof-sum-ref-1.out" }
