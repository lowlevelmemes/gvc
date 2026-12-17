// A variable or a global initialized with nil is a voidptr.
__global (
	bitmap = unsafe { nil }
)

fn main() {
	mut page := unsafe { nil }
	println(page == unsafe { nil })
	page = unsafe { voidptr(u64(16)) }
	println(u64(page))
	bitmap = unsafe { voidptr(u64(32)) }
	println(u64(bitmap))
}
