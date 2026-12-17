// Without a garbage collector, an array that grows leaves its old storage
// to the copies of the array that share it, rather than freeing it.
// { dg-options "-fv-gc=none" }
module main

fn grow(mut a []int, b []int) int {
	for i in 0 .. 1000 {
		a << i
	}
	// Memory that freed storage of `a` would be reused for.
	mut junk := [][]int{}
	for _ in 0 .. 1000 {
		junk << [99]
	}
	return b[0] + junk.len - 1000
}

fn main() {
	mut a := [7]
	println(grow(mut a, a))
	mut c := [1, 2, 3]
	d := c
	for i in 0 .. 100 {
		c << i
	}
	println(d)
}

// { dg-do run }
// { dg-output-file "nogc-grow-1.out" }
