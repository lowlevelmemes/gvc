// A variable or a global initialized with nil is a voidptr.
__global (
	bitmap = unsafe { nil }
)

fn main() {
	mut page := unsafe { nil }
	println(page == unsafe { nil })
	page = voidptr(u64(16))
	println(u64(page))
	bitmap = voidptr(u64(32))
	println(u64(bitmap))
}

// { dg-do run }
// { dg-output-file "nil-voidptr.out" }
