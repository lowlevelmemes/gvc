// As V's documentation has it, an integer cast of a mutable struct
// parameter, which refers to the caller's struct, is that struct's address.
struct S {
mut:
	x int
}

fn addr(mut s S) u64 {
	return u64(s)
}

fn (mut s S) self_addr() u64 {
	return unsafe { u64(s) }
}

fn main() {
	mut s := S{}
	println(addr(mut s) == u64(&s))
	println(s.self_addr() == u64(&s))
}

// { dg-output-file "mut-struct-addr-1.out" }
