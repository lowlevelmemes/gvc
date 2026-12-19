// T{} of a generic T is a literal of its type argument, also when one
// instance makes it an array and another a map.
module main

struct Shape {
	n int
}

fn make[T]() T {
	return T{}
}

fn main() {
	a := make[[]int]()
	m := make[map[string]int]()
	b := make[[]string]()
	n := make[map[int]bool]()
	s := make[Shape]()
	f := make[[2]int]()
	println('${a} ${m} ${b} ${n} ${s.n} ${f}')
	mut m2 := make[map[string]int]()
	m2['k'] = 1
	println(m2)
}

// { dg-output-file "generic-init-coll-1.out" }
