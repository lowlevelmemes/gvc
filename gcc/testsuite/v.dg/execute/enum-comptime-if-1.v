// { dg-do run }
// Enum values from constants that `$if` expressions give.
const ptr_bytes = $if x64 { 8 } $else { 4 }
const flag_value = $if my_flag ? { 1 } $else $if x64 || x32 { 2 } $else { 3 }

enum Sizes {
	ptr  = ptr_bytes
	next
	flag = flag_value
	neg  = $if x64 || x32 { -5 } $else { -6 }
}

fn main() {
	println(int(Sizes.ptr) == int(sizeof(voidptr)))
	println(int(Sizes.next) == int(sizeof(voidptr)) + 1)
	println(int(Sizes.flag))
	println(int(Sizes.neg))
	println(Sizes.next)
}

// { dg-output-file "enum-comptime-if-1.out" }
