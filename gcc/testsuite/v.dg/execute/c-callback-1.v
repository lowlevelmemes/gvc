// { dg-do run }
// { dg-output-file "c-callback-1.out" }
// A V function passed by name to a callback parameter of a C function takes
// and returns the ints of C.

fn C.call_with(f fn (int, voidptr) int, x i64) int
fn C.call_i32(f fn (int) int, x i64) int
fn C.abs(x int) i32

@[export: 'call_with']
fn call_with(f fn (i32, voidptr) i32, x i64) i32 {
	return f(i32(x), unsafe { nil })
}

@[export: 'call_i32']
fn call_i32(f fn (i32) i32, x i64) i32 {
	return f(i32(x))
}

fn twice(x int, data voidptr) int {
	println(x)
	return x * 2
}

fn less(x int) i32 {
	return i32(x) - 1
}

fn main() {
	println(C.call_with(twice, -21))
	println(C.call_with(twice, 7))
	println(C.call_i32(C.abs, -9))
	println(C.call_i32(less, -9))
}
