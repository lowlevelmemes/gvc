// As with the official compiler, an index behind `#` counts from the end
// when it is negative, also at run time, for reading, writing and in or
// blocks, and in if guards as it does elsewhere.
module main

fn main() {
	mut values := [10, 20, 30]
	last := i64(-1)
	println(values#[last])
	values#[last] = 32
	println(values)
	k := -3
	println(values#[k])
	println(values#[k - 1] or { -1 })
	if v := values#[last] {
		println('guard ${v}')
	}
	if v := values#[-4] {
		println('guard ${v}')
	} else {
		println('guard none')
	}
	s := 'abc'
	println(s#[last])
	println(s#[i64(-4)] or { u8(0) })
	if c := s#[-2] {
		println('${c:c}')
	}
	fixed := [1, 2, 3]!
	println(fixed#[last])
	u := u64(1)
	println(values#[u])
}

// { dg-do run }
// { dg-output "30(\r\n|\n|\r)\\\[10, 20, 32\\\](\r\n|\n|\r)10(\r\n|\n|\r)-1(\r\n|\n|\r)guard 32(\r\n|\n|\r)guard none(\r\n|\n|\r)99(\r\n|\n|\r)0(\r\n|\n|\r)b(\r\n|\n|\r)3(\r\n|\n|\r)20" }
