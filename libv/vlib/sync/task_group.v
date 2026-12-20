// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module sync

@[heap]
struct CancelFlag {
mut:
	v u32
}

// TaskContext lets the tasks of a TaskGroup observe its cancellation.
pub struct TaskContext {
	flag &CancelFlag = unsafe { nil }
}

// is_cancelled reports whether the group of the task was cancelled.
pub fn (ctx TaskContext) is_cancelled() bool {
	return ctx.flag != unsafe { nil } && C.atomic_load_u32(&ctx.flag.v) != 0
}

// check_cancelled returns an error when the group of the task was
// cancelled.
pub fn (ctx TaskContext) check_cancelled() ! {
	if ctx.is_cancelled() {
		return error('task group cancelled')
	}
}

// TaskGroup runs tasks returning !T concurrently, and joins them.
@[heap]
pub struct TaskGroup[T] {
mut:
	threads []thread !T
	flag    &CancelFlag = unsafe { nil }
	waited  bool
	scoped  bool
}

// new_task_group returns a group whose owner must call wait().
pub fn new_task_group[T]() &TaskGroup[T] {
	return &TaskGroup[T]{
		flag: &CancelFlag{}
	}
}

// spawn starts `task` in a new thread of the group.
pub fn (mut g TaskGroup[T]) spawn(task fn () !T) ! {
	if isnil(g.flag) {
		return error('task group: not made by new_task_group')
	}
	if g.waited {
		return error('task group: spawn after wait')
	}
	g.threads << spawn task()
}

// cancel asks the tasks of the group to stop; they observe it through
// their TaskContext.
pub fn (mut g TaskGroup[T]) cancel() {
	if !isnil(g.flag) {
		C.atomic_store_u32(&g.flag.v, 1)
	}
}

// context returns the TaskContext of the group.
pub fn (g &TaskGroup[T]) context() TaskContext {
	return TaskContext{
		flag: g.flag
	}
}

fn (mut g TaskGroup[T]) join() ![]T {
	g.waited = true
	mut results := []T{cap: g.threads.len}
	mut first := ''
	mut failed := false
	mut code := 0
	for t in g.threads {
		r := t.wait() or {
			if !failed {
				failed = true
				first = err.msg()
				code = err.code()
				g.cancel()
			}
			continue
		}
		results << r
	}
	// Like upstream, a joined group is done: its context reads as
	// cancelled.
	g.cancel()
	if failed {
		return error_with_code(first, code)
	}
	return results
}

// wait joins every task, and returns their results in submission order,
// or the first error of a task.
pub fn (mut g TaskGroup[T]) wait() ![]T {
	if g.waited || g.scoped {
		return error('task group: wait called twice or inside with_task_group')
	}
	return g.join()
}

// with_task_group runs `body`, which spawns tasks in a group, then joins
// them all and returns their results in submission order.  An error of
// `body` cancels the group and takes precedence over the errors of the
// tasks.
pub fn with_task_group[T](body fn (mut g TaskGroup[T]) !) ![]T {
	mut g := new_task_group[T]()
	g.scoped = true
	body(mut g) or {
		g.cancel()
		g.join() or {}
		return err
	}
	return g.join()
}
