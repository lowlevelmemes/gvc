// The functions for arenas, of which there are none.
// { dg-do run }
// { dg-output-file "prealloc-api-1.out" }

fn main() {
	s := 'a'.repeat(3)
	unsafe {
		println(prealloc_scope_owns(nil, s.str))
		lo, hi := prealloc_scope_address_range(nil)
		println('${lo} ${hi}')
		from, to := prealloc_scope_unowned_interval(nil, s.str)
		println('${from} ${to}')
		println(prealloc_scope_allocated_size(nil))
		println(prealloc_scope_reenter(nil, 0))
		println(isnil(prealloc_scope_suspend(nil)))
		scope := prealloc_scope_begin()
		t := 'b'.repeat(3)
		println(prealloc_scope_owns(scope, t.str))
		prealloc_scope_leave(scope)
		prealloc_scope_free_after(scope)
		other := prealloc_scope_begin()
		prealloc_scope_end(other)
		println(isnil(prealloc_scope_retain_current()))
		println(t)
	}
	stats := prealloc_stats_snapshot()
	println('${stats.enabled} ${stats.allocation_count} ${stats.allocated_bytes}')
}
