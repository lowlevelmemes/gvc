// As with the official compiler, a value of any type passes by reference
// to a parameter that is a reference to its type; a local that the callee
// keeps a reference to lives on the heap.
module main

struct P {
	x int
}

struct Keeper {
mut:
	s &string = unsafe { nil }
	n &int    = unsafe { nil }
}

fn (mut k Keeper) keep(s &string, n &int) {
	k.s = s
	k.n = n
}

fn str_len(s &string) int {
	return s.len
}

fn px(p &P) int {
	return p.x
}

fn arr_len(a &[]int) int {
	return a.len
}

fn deref(n &int) int {
	return *n
}

@[noinline]
fn fill(mut k Keeper) {
	x := 'kept ' + 'string'
	n := 42
	k.keep(x, n)
}

@[noinline]
fn clobber() int {
	mut buf := [64]u64{}
	for i in 0 .. 64 {
		buf[i] = u64(i) * 0x0101010101010101
	}
	return int(buf[63] & 0xff)
}

fn main() {
	s := 'abc'
	println(str_len(s))
	println(px(P{3}))
	arr := [1, 2]
	println(arr_len(arr))
	n := 5
	println(deref(n))
	mut k := Keeper{}
	fill(mut k)
	println(clobber())
	println(*k.s)
	println(*k.n)
}

// { dg-do run }
// { dg-output-file "implicit-ref-1.out" }
