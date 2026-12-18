// The builtins that give stack frames are those of GCC, for code that walks
// or scans the stack.
module main

fn C.__builtin_frame_address(level u32) voidptr
fn C.__builtin_return_address(level u32) voidptr
fn C.__builtin_unwind_init()

@[noinline]
fn deeper() u64 {
	return u64(C.__builtin_frame_address(0))
}

@[noinline]
fn inner(outer u64) bool {
	C.__builtin_unwind_init()
	here := u64(C.__builtin_frame_address(0))
	// A frame is below its caller's.
	return here < outer && deeper() < here
		&& C.__builtin_return_address(0) != unsafe { nil }
}

fn main() {
	println(inner(u64(C.__builtin_frame_address(0))))
}

// { dg-do run }
// { dg-output-file "frame-builtins-1.out" }
