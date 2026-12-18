// As with the official compiler, the `init:` expression of an array is
// evaluated for each element when it calls or makes values of their own.
struct Counter {
mut:
	n int
}

fn (mut c Counter) next() int {
	c.n++
	return c.n
}

fn main() {
	mut c := Counter{}
	a := []int{len: 3, init: c.next()}
	println(a)
	println(c.n)
	chs := []chan int{len: 2, init: chan int{cap: 1}}
	println(voidptr(chs[0]) == voidptr(chs[1]))
	refs := []&Counter{len: 2, init: &Counter{}}
	println(voidptr(refs[0]) == voidptr(refs[1]))
	b := []int{len: 2, init: 7}
	println(b)
}

// { dg-do run }
// { dg-output "\\\[1, 2, 3\\\](\r\n|\n|\r)3(\r\n|\n|\r)false(\r\n|\n|\r)false(\r\n|\n|\r)\\\[7, 7\\\]" }
