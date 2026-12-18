// Fixed arrays pass where arrays of their elements are expected: copied
// into arrays, and borrowed by mut and reference array parameters, which
// may keep them.
struct S {
	a []int
}

fn take(a []int) int {
	return a.len
}

fn change(mut a []int) {
	a[0] = 9
}

fn pass_through(mut a []int) []int {
	return a
}

fn keep_header(mut a []int) &[]int {
	return &a
}

fn keep_ref(a &[]int) &[]int {
	return a
}

fn keep_opt(a ?&[]int) ?&[]int {
	return a
}

fn read_ref(a &[]int) int {
	return a[0] + a[1]
}

fn overwrite_stack() int {
	b := [7, 7, 7, 7, 7, 7, 7, 7]!
	return b[3]
}

@[noinline]
fn returned_whole() []int {
	mut x := [1, 2, 3]!
	return pass_through(mut x)
}

@[noinline]
fn returned_header() &[]int {
	mut x := [4, 5, 6]!
	return keep_header(mut x)
}

@[noinline]
fn returned_ref() &[]int {
	x := [10, 11]!
	return keep_ref(x)
}

@[noinline]
fn returned_opt() ?&[]int {
	x := [20, 21]!
	return keep_opt(x)
}

fn main() {
	f := [1, 2]!
	mut d := []int{}
	d = f
	d[1] = 7
	println(d)
	println(f)
	s := S{
		a: f
	}
	println(s.a)
	println(take(f))
	mut g := [1, 2]!
	change(mut g)
	println(g)
	println(read_ref(g))
	println(read_ref(&g))
	w := returned_whole()
	println(overwrite_stack())
	println(w)
	h := returned_header()
	println(overwrite_stack())
	println(*h)
	r := returned_ref()
	println(overwrite_stack())
	println(*r)
	o := returned_opt() or { panic('none') }
	println(overwrite_stack())
	println(*o)
}

// { dg-do run }
// { dg-output "\\\[1, 7\\\](\r\n|\n|\r)\\\[1, 2\\\](\r\n|\n|\r)\\\[1, 2\\\](\r\n|\n|\r)2(\r\n|\n|\r)\\\[9, 2\\\](\r\n|\n|\r)11(\r\n|\n|\r)11(\r\n|\n|\r)7(\r\n|\n|\r)\\\[1, 2, 3\\\](\r\n|\n|\r)7(\r\n|\n|\r)\\\[4, 5, 6\\\](\r\n|\n|\r)7(\r\n|\n|\r)\\\[10, 11\\\](\r\n|\n|\r)7(\r\n|\n|\r)\\\[20, 21\\\]" }
