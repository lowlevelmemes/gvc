// The builtins that give stack frames are those of GCC, for code that walks
// or scans the stack.
module main

fn C.__builtin_frame_address(level u32) voidptr
fn C.__builtin_return_address(level u32) voidptr
fn C.__builtin_unwind_init()

@[noinline]
fn inner(outer u64) bool {
	C.__builtin_unwind_init()
	mut local := u64(0)
	here := u64(C.__builtin_frame_address(0))
	// A frame is below its caller's, and its locals below the frame.
	return here < outer && u64(&local) < here
		&& C.__builtin_return_address(0) != unsafe { nil }
}

fn main() {
	println(inner(u64(C.__builtin_frame_address(0))))
}

// { dg-do run }
// { dg-output-file "frame-builtins-1.out" }
