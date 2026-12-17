// As with the official V compiler, == and != on references to structs
// compare what they refer to, but for immutable reference parameters,
// which compare by address; index(), in and the equality of arrays compare
// references by address, and a reference compared with a value compares
// what it refers to.
struct N {
	id int
}

fn both_params(a &N, b &N) bool {
	return a == b
}

fn param_and_local(a &N) bool {
	b := &N{
		id: a.id
	}
	return a == b
}

fn local_and_param(a &N) bool {
	b := &N{
		id: a.id
	}
	return b == a
}

fn mut_params(mut a N, mut b N) bool {
	return a == b
}

struct Holder {
	p &N
}

fn main() {
	x := &N{1}
	y := &N{1}
	println('locals: ${x == y}')
	println('both_params: ${both_params(x, y)}')
	println('param_and_local: ${param_and_local(x)}')
	println('local_and_param: ${local_and_param(x)}')
	mut m := N{1}
	mut n := N{1}
	println('mut_params: ${mut_params(mut m, mut n)}')
	h1 := Holder{x}
	h2 := Holder{y}
	println('fields: ${h1.p == h2.p}')
	arr := [x, y]
	println('elems: ${arr[0] == arr[1]}')
	println('addr: ${voidptr(x) == voidptr(y)}')
	println('index: ${arr.index(y)}')
	println('in: ${y in [x]}')
	println('arr eq: ${[x] == [y]}')
	println('value: ${x == N{1}} ${N{2} != y}')
	z := &N(unsafe { nil })
	println('nil: ${z == unsafe { nil }}')
}

// { dg-do run }
// { dg-output-file "eq-struct-ref-1.out" }
