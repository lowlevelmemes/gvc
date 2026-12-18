// The elements of a fixed array field of structs get the defaults of
// their struct, as with the official compiler, also with a size from $d().
module main

struct Job {
	id   string = $d('id', 'Job')
	n    int    = 3
	tags []string
}

struct App {
	jobs [$d('jobs', 2)]Job
	one  Job
}

fn main() {
	app := App{}
	println(app.one.id)
	for i, job in app.jobs {
		println('${i} ${job.id} ${job.n} ${job.tags.len}')
	}
	explicit := App{
		one: Job{
			id: 'mine'
		}
	}
	println('${explicit.one.id} ${explicit.jobs[1].id}')
}

// { dg-do run }
// { dg-output-file "fixed-field-defaults-1.out" }
