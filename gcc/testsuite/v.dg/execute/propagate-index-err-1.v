// As with the official compiler, an index out of range that ! propagates
// from a function returning a result fails with none, and a missing map
// key with an error of its own.
module main

fn arr_at(a []int, i i64) !int {
	return a#[i]!
}

fn str_at(s string, i int) !u8 {
	return s[i]!
}

fn map_at(m map[string]int, k string) !int {
	return m[k]!
}

fn main() {
	values := [10, 20, 30]
	println(arr_at(values, -2) or { -1 })
	println(arr_at(values, -9) or { '${err}'.len })
	println(arr_at(values, 3) or {
		println('${err}')
		-1
	})
	println(str_at('abc', 7) or {
		println(err.msg())
		0
	})
	println(map_at({
		'a': 1
	}, 'b') or {
		println(err.msg())
		0
	})
}

// { dg-do run }
// { dg-output "20(\r\n|\n|\r)4(\r\n|\n|\r)none(\r\n|\n|\r)-1(\r\n|\n|\r)(\r\n|\n|\r)0(\r\n|\n|\r)map key does not exist(\r\n|\n|\r)0" }
