// IError has the official builtin module's unsafe free().
module main

fn fail() ! {
	return error('x')
}

fn main() {
	fail() or {
		println(err.msg())
		unsafe { err.free() }
	}
	println('ok')
}

// { dg-do run }
// { dg-output "x(\r\n|\n|\r)ok" }
