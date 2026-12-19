// T{} of a generic T that is a reference allocates what it refers to: a
// chain of heap slots for references to references, which ends in the zero
// value of a struct, a sum, an array or a map; and, as safe code has no
// null references, of a number or a string too, where the official
// compiler makes a null reference.  Sum{} is the zero value of its first
// variant.
module main

struct Point {
	name string = 'p'
mut:
	x int
}

type Shape = Point | int

fn new_value[T]() T {
	return T{}
}

fn main() {
	p2 := new_value[&&Point]()
	println('${(**p2).x} ${(**p2).name}')
	p3 := new_value[&&&Point]()
	mut other := new_value[&&&Point]()
	(***other).x = 5
	println('${(***p3).x} ${(***other).x}')
	s := new_value[&&Shape]()
	println(**s)
	f := new_value[&&[2]int]()
	println(**f)
	a := new_value[&[]int]()
	println(a.len)
	m := new_value[&map[string]int]()
	println(m.len)
	i := new_value[&int]()
	println(*i)
	i2 := new_value[&&string]()
	println('[${**i2}]')
	println(new_value[Shape]())
	z := Shape{}
	println(z)
}

// { dg-output-file "generic-init-ref-1.out" }
