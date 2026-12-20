// What a thread gets by reference outlives the function that starts it,
// which returns first: views of arrays, the header of a fixed array, a
// temporary receiver and a field of a local.
// { dg-do run }
// { dg-output-file "spawn-frame-1.out" }

import time

struct Big {
	a [32]u64
	s string
}

struct Outer {
	n   int
	big Big
}

fn make() Big {
	return Big{
		a: [32]u64{init: 5}
		s: 'abc'
	}
}

fn (b &Big) work() u64 {
	time.sleep(20 * time.millisecond)
	return b.a[0] + b.a[31] + u64(b.s.len)
}

fn sum_big(b &Big) u64 {
	time.sleep(20 * time.millisecond)
	return b.a[0] + b.a[31] + u64(b.s.len)
}

fn change(mut a []int) int {
	time.sleep(20 * time.millisecond)
	a[0] = 42
	return a[0] + a[1]
}

fn scrub(n int) int {
	mut x := [256]int{}
	for i in 0 .. 256 {
		x[i] = n + i
	}
	mut s := 0
	for v in x {
		s += v
	}
	return s
}

fn fixed_view() thread int {
	mut fixed := [4]int{init: 3}
	return spawn change(mut fixed[..])
}

fn fixed_whole() thread int {
	mut fixed := [4]int{init: 3}
	return spawn change(mut fixed)
}

fn array_view() thread int {
	mut arr := []int{len: 6, init: 3}
	return spawn change(mut arr[1..4])
}

fn value_view() thread int {
	f := change
	mut fixed := [4]int{init: 3}
	return spawn f(mut fixed[1..])
}

fn field_ref() thread u64 {
	o := Outer{
		big: make()
	}
	return spawn sum_big(&o.big)
}

fn temp_receiver() thread u64 {
	return spawn make().work()
}

fn main() {
	threads := [fixed_view(), fixed_whole(), array_view(), value_view()]
	big := [field_ref(), temp_receiver()]
	println(scrub(3000) > 0)
	r := threads.wait()
	assert r == [45, 45, 45, 45]
	println(r)
	b := big.wait()
	assert b == [u64(13), 13]
	println(b)
}
