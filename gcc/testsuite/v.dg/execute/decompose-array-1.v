// { dg-do run }
// { dg-output-file "decompose-array-1.out" }
// An array of arrays supplies an array parameter and what the variadic
// parameter after it collects, as V's library module arrays has it.

fn concat[T](a []T, b ...T) []T {
	mut r := a.clone()
	for x in b {
		r << x
	}
	return r
}

fn pair() [][]int {
	return [[0], [1, 2, 3]]
}

fn one() [][]int {
	return [[7]]
}

fn many() [][]int {
	return [[0], [1], [2]]
}

fn safe() {
	defer {
		println(recover() or { 'no panic' })
	}
	println(concat[int](...many()))
}

fn main() {
	println(concat[int](...pair()))
	println(concat[int](...one()))
	println(concat([0], ...[1, 2]))
	safe()
}
