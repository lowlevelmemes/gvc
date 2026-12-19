// As with the official compiler, none assigned to a result global makes it
// fail, and a result is none where it fails.
@[has_globals]
module main

__global global_res !int

fn f(ok bool) !int {
	if ok {
		return 3
	}
	return error('no')
}

fn main() {
	global_res = 6
	println(global_res == none)
	println(global_res or { -1 })
	global_res = none
	println(global_res == none)
	println(none == global_res)
	println(global_res or { -1 })
	global_res = 7
	println(global_res != none)
	println(f(true) == none)
	println(f(false) == none)
	println(none != f(false))
}

// { dg-output-file "result-none-1.out" }
