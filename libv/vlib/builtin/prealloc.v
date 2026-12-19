// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the
// GPL version 3 with the GCC Runtime Library Exception.
module builtin

// The functions for the arenas of V's -prealloc mode, which gvc does not
// have: all memory is that of the heap here.  There are no arenas, so that
// none is begun, and none owns any memory.

// PreallocStats is what the arenas have allocated: nothing here.
pub struct PreallocStats {
pub:
	enabled          bool
	allocation_count u64
	allocated_bytes  u64
}

// prealloc_stats_snapshot returns what all arenas have allocated.
pub fn prealloc_stats_snapshot() PreallocStats {
	return PreallocStats{}
}

// prealloc_discard_pages lets the system take back the pages of `size` bytes
// at `start`.
@[unsafe]
pub fn prealloc_discard_pages(start voidptr, size uint) {
}

// prealloc_block_pool_set_limit sets how many bytes of unused blocks are kept.
@[unsafe]
pub fn prealloc_block_pool_set_limit(bytes i64) {
}

// prealloc_block_pool_idle_bytes returns the bytes of the unused blocks kept.
pub fn prealloc_block_pool_idle_bytes() i64 {
	return 0
}

// prealloc_heap_begin has the thread allocate from the heap until
// prealloc_heap_end() is called with what it returns.
@[unsafe]
pub fn prealloc_heap_begin() voidptr {
	return unsafe { nil }
}

// prealloc_heap_end ends what prealloc_heap_begin() began.
@[unsafe]
pub fn prealloc_heap_end(token voidptr) {
}

// prealloc_thread_cleanup frees the arena of the current thread.
@[unsafe]
pub fn prealloc_thread_cleanup() {
}

// prealloc_keep_memory_at_exit leaves the arenas to the system at exit.
@[unsafe]
pub fn prealloc_keep_memory_at_exit() {
}

// prealloc_keep_freed_memory leaves blocks that are freed to the system too.
@[unsafe]
pub fn prealloc_keep_freed_memory() {
}

// prealloc_scope_begin begins an arena inside the current one, and returns
// it: none here, which the functions below take.
@[unsafe]
pub fn prealloc_scope_begin() voidptr {
	return unsafe { nil }
}

// prealloc_scope_checkpoint names a point in the trace of the arenas.
@[unsafe]
pub fn prealloc_scope_checkpoint(label &char) {
}

// prealloc_scope_retain_current keeps the current arena until
// prealloc_scope_release() is called with what it returns.
@[unsafe]
pub fn prealloc_scope_retain_current() voidptr {
	return unsafe { nil }
}

// prealloc_scope_release gives up an arena that was retained.
@[unsafe]
pub fn prealloc_scope_release(scope_ptr voidptr) {
}

// prealloc_scope_end ends an arena and frees it.
@[unsafe]
pub fn prealloc_scope_end(scope_ptr voidptr) {
}

// prealloc_scope_leave ends an arena without freeing it.
@[unsafe]
pub fn prealloc_scope_leave(scope_ptr voidptr) {
}

// prealloc_scope_reenter begins an arena that was left again, and tells
// whether it could.
@[unsafe]
pub fn prealloc_scope_reenter(scope_ptr voidptr, keep_bytes int) bool {
	return false
}

// prealloc_scope_suspend makes the arena around one the current one until
// prealloc_scope_resume() is called with what it returns.
@[unsafe]
pub fn prealloc_scope_suspend(scope_ptr voidptr) voidptr {
	return unsafe { nil }
}

// prealloc_scope_resume resumes a suspended arena.
@[unsafe]
pub fn prealloc_scope_resume(scope_ptr voidptr, state voidptr) {
}

// prealloc_scope_owns tells whether `ptr` points into an arena.
@[unsafe]
pub fn prealloc_scope_owns(scope_ptr voidptr, ptr voidptr) bool {
	return false
}

// prealloc_scope_unowned_interval returns the bounds of the addresses around
// `ptr` that an arena does not own: all addresses.
@[unsafe]
pub fn prealloc_scope_unowned_interval(scope_ptr voidptr, ptr voidptr) (uint, uint) {
	return 0, ~uint(0)
}

// prealloc_scope_address_range returns the bounds of the addresses of an
// arena.
@[unsafe]
pub fn prealloc_scope_address_range(scope_ptr voidptr) (uint, uint) {
	return 0, 0
}

// prealloc_scope_allocated_size returns how many bytes an arena has.
@[unsafe]
pub fn prealloc_scope_allocated_size(scope_ptr voidptr) uint {
	return 0
}

// prealloc_scope_abandon ends an arena and never frees it.
@[unsafe]
pub fn prealloc_scope_abandon(scope_ptr voidptr) {
}

// prealloc_scope_free_after frees an arena that was left.
@[unsafe]
pub fn prealloc_scope_free_after(scope_ptr voidptr) {
}
