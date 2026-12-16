// Values computed during compilation size arrays and number enum members.
fn pow2(n int) int {
	mut v := 1
	for _ in 0 .. n {
		v *= 2
	}
	return v
}

const capacity = $comptime(pow2(3))

struct Buffer {
	data [capacity]u8
}

@[comptime]
fn twice(n int) int {
	return n * 2
}

enum Size {
	small = twice(2)
	large = $comptime(pow2(4))
	next
}

fn check() {
	assert pow2(10) == 1024
}

$comptime(check())

fn main() {
	b := Buffer{}
	println(b.data.len)
	println(int(Size.small))
	println(int(Size.large))
	println(int(Size.next))
	arr := [capacity]int{}
	println(arr.len)
	println($comptime(pow2(5)) + 1)
}

// { dg-do run }
// { dg-output-file "ctfe-2.out" }
