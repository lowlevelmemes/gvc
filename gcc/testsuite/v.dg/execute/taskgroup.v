import sync

fn main() {
	results := sync.with_task_group[int](fn (mut group sync.TaskGroup[int]) ! {
		for i in 0 .. 4 {
			id := i
			group.spawn(fn [id] () !int {
				return id * 10
			})!
		}
	})!
	println(results)
	r2 := sync.with_task_group[int](fn (mut group sync.TaskGroup[int]) ! {
		group.spawn(fn () !int {
			return error('child failed')
		})!
		group.spawn(fn () !int {
			return 1
		})!
	}) or {
		println('error: ${err}')
		[]int{}
	}
	println(r2)
	mut g := sync.new_task_group[string]()
	g.spawn(fn () !string {
		return 'a'
	})!
	g.spawn(fn () !string {
		return 'b'
	})!
	println(g.wait()!)
	ctx := g.context()
	println(ctx.is_cancelled())
}

// { dg-do run }
// { dg-output-file "taskgroup.out" }
