// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the
// GPL version 3 with the GCC Runtime Library Exception.
module builtin

fn C.__v_gc_is_enabled() i32
fn C.__v_gc_collect()
fn C.__v_gc_set_enabled(on i32)
fn C.__v_gc_heap_usage(out &u64)
fn C.__v_gc_memory_use() u64

// GCHeapUsage is what gc_heap_usage returns, in bytes.
pub struct GCHeapUsage {
pub:
	heap_size      uint // Obtained from the system and not returned to it.
	free_bytes     uint // The part of heap_size that is free.
	total_bytes    uint // Allocated since the program started.
	unmapped_bytes uint // Free and returned to the system.
	bytes_since_gc uint // Allocated since the last collection.
}

// FnGC_WarnCB is the type of the warnings of the garbage collector.
pub type FnGC_WarnCB = fn (const_msg &char, arg uint)

// gc_is_enabled returns whether the garbage collector runs: it does not
// with -fv-gc=none, in freestanding programs, nor after gc_disable.
pub fn gc_is_enabled() bool {
	return C.__v_gc_is_enabled() != 0
}

// gc_collect runs the garbage collector now.
pub fn gc_collect() {
	C.__v_gc_collect()
}

// gc_enable lets the garbage collector run again after gc_disable.
pub fn gc_enable() {
	C.__v_gc_set_enabled(1)
}

// gc_disable keeps the garbage collector from running, until gc_enable.
pub fn gc_disable() {
	C.__v_gc_set_enabled(0)
}

// gc_check_leaks reports leaks with a leak detecting collector, which gvc
// has none of: it does nothing.
pub fn gc_check_leaks() {}

// gc_heap_usage returns the sizes of the heap of the garbage collector,
// all zero without one.
pub fn gc_heap_usage() GCHeapUsage {
	mut out := [5]u64{}
	C.__v_gc_heap_usage(&out[0])
	return GCHeapUsage{
		heap_size:      uint(out[0])
		free_bytes:     uint(out[1])
		total_bytes:    uint(out[2])
		unmapped_bytes: uint(out[3])
		bytes_since_gc: uint(out[4])
	}
}

// gc_memory_use returns the bytes of the heap of the garbage collector
// that are in use, or 0 without one.
pub fn gc_memory_use() uint {
	return uint(C.__v_gc_memory_use())
}
