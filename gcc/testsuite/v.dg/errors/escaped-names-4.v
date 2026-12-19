// `@name` and `name` are two names but for the values of enums.
// { dg-do compile }

struct Job {
	@type int
}

struct Task {
	kind int
}

enum Kind {
	@type
	other
}

interface Locker {
	@lock() int
}

struct Plain {}

fn (p Plain) lock() int {
	return 1
}

fn @plain() {}

fn main() {
	j := Job{
		@type: 1
	}
	println(j.@type)
	println(j.type) // { dg-error "has no field 'type'" }
	println(Task{1}.@kind) // { dg-error "has no field '@kind'" }
	println(Kind.type)
	println(Kind.@other) // { dg-error "has no member '@other'" }
	println(Locker(Plain{}).@lock()) // { dg-error "does not implement interface 'Locker'" }
	@plain()
	plain() // { dg-error "plain" }
}
