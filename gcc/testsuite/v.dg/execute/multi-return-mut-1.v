// A call giving several values among the other arguments of a call passes
// them as their arguments, `mut` ones passed as such, as with the official
// compiler; the call is evaluated once.
module main

struct C {
mut:
	value int
}

fn pair(mut calls []int, n int) (int, int) {
	calls << n
	return n, n + 1
}

fn bump(mut c C) int {
	c.value++
	return 0
}

fn retarget(a int, b int, mut value &C, marker int) {
	value = &C{
		value: a + b + marker
	}
}

fn add(a int, b int, mut c C) {
	c.value += a + b
}

fn main() {
	mut calls := []int{}
	mut later := C{}
	mut direct := &C{
		value: 5
	}
	retarget(pair(mut calls, 1), mut direct, 0)
	println(direct.value)
	retarget(pair(mut calls, 2), mut direct, bump(mut later))
	println('${direct.value} ${later.value}')
	mut c := C{}
	add(pair(mut calls, 3), mut c)
	println('${c.value} ${calls}')
}

// { dg-do run }
// { dg-output-file "multi-return-mut-1.out" }
