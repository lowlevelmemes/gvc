// { dg-do compile }
// A V function of i32s is none of ints, also where C calls it.

fn C.call_i32(f fn (int) int, x i64) int

fn narrow(x i32) i32 {
	return x - 1
}

fn main() {
	println(C.call_i32(narrow, -5)) // { dg-error "cannot use 'fn \\(i32\\) i32' as 'fn \\(int\\) int' in C argument" }
}
