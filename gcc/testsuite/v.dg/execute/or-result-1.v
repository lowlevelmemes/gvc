// As with the official compiler, an or block where a result of its
// payload is expected, as by a return, may give a result, or an error
// value, which fails it.
module main

struct CustomError {
	Error
}

fn (e CustomError) msg() string {
	return 'custom'
}

fn inner(fail bool) !int {
	if fail {
		return error('inner')
	}
	return 1
}

fn reject(e IError) !int {
	return error('rejected: ${e.msg()}')
}

fn custom(fail bool) !int {
	return inner(fail) or { CustomError{} }
}

fn passed(fail bool) !int {
	return inner(fail) or { reject(err) }
}

fn fallback(fail bool) !int {
	return inner(fail) or { 5 }
}

fn main() {
	println(custom(false) or { -1 })
	custom(true) or { println(err.msg()) }
	passed(true) or { println(err.msg()) }
	println(fallback(true) or { -1 })
}

// { dg-do run }
// { dg-output "1(\r\n|\n|\r)custom(\r\n|\n|\r)rejected: inner(\r\n|\n|\r)5" }
