// { dg-do run }
// As with the official compiler, `it` is the index of the element, as `index`
// is, in the initializer of a dynamic array, but not in that of a fixed one.

fn main() {
	a := []int{len: 3, init: it * 2}
	println(a)
	b := [5, 6].map([]int{len: 2, init: it + index})
	println(b)
	it := 7
	c := []int{len: 2, init: it}
	println('${c} ${it}')
	d := [3]int{init: it}
	println(d)
}

// { dg-output-file "array-init-it-1.out" }
