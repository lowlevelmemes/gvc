// As with the official compiler, a V function's voidptr takes a variable,
// or a part of one, by its address, and an array literal, and Channel's
// push takes a literal; a local whose address a callee keeps lives on the
// heap.
module main

struct Msg {
	n int
}

struct Keeper {
mut:
	p voidptr
}

fn (mut k Keeper) keep(p voidptr) {
	k.p = p
}

fn read_int(p voidptr) int {
	return unsafe { *&int(p) }
}

fn read_str(p voidptr) string {
	return unsafe { *&string(p) }
}

fn read_len(p voidptr) int {
	return unsafe { (&[]int(p)).len }
}

fn kept(mut k Keeper) {
	x := 42
	k.keep(x)
}

fn clobber() int {
	a := [64]int{init: index}
	return a[63]
}

struct Channel {}

fn (c Channel) push(p voidptr) {
	println(read_str(p))
}

fn main() {
	x := 7
	println(read_int(x))
	s := 'hi'
	println(read_str(s))
	arr := [1, 2, 3]
	println(read_len(arr))
	println(read_len([4, 5]))
	m := Msg{9}
	println(read_int(m.n))
	println(read_int(arr[1]))
	mut k := Keeper{}
	kept(mut k)
	clobber()
	println(read_int(k.p))
	Channel{}.push('pushed')
}

// { dg-do run }
// { dg-output "7(\r\n|\n|\r)hi(\r\n|\n|\r)3(\r\n|\n|\r)2(\r\n|\n|\r)9(\r\n|\n|\r)2(\r\n|\n|\r)42(\r\n|\n|\r)pushed" }
