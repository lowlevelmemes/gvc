// { dg-do run }
// { dg-output-file "part-addr-heap-1.out" }

type Buffer = [16]u8

struct Pair {
mut:
	a int
	b int
}

struct Holder {
mut:
	p &int = unsafe { nil }
}

@[noinline]
fn use_the_stack(n int) int {
	mut buf := [64]u64{}
	for i in 0 .. 64 {
		buf[i] = u64(i + n)
	}
	return if n > 0 { use_the_stack(n - 1) + int(buf[n % 64]) } else { 0 }
}

// A variable an address into which is kept outlives its function.
fn appended(mut values []&u8) {
	mut buf := Buffer{}
	buf[0] = 7
	values << unsafe { &buf[0] }
	mut plain := [16]u8{}
	plain[1] = 8
	values << unsafe { &plain[1] }
}

fn returned() &int {
	mut p := Pair{1, 2}
	p.b = 9
	return &p.b
}

fn assigned(mut h Holder) {
	mut p := Pair{3, 4}
	h.p = &p.a
}

fn in_literal() []&int {
	mut p := Pair{5, 6}
	return [&p.a, &p.b]
}

fn main() {
	mut bytes := []&u8{}
	appended(mut bytes)
	r := returned()
	mut h := Holder{}
	assigned(mut h)
	l := in_literal()
	_ = use_the_stack(10)
	println(*bytes[0])
	println(*bytes[1])
	println(*r)
	println(*h.p)
	println(*l[0] + *l[1])
}
