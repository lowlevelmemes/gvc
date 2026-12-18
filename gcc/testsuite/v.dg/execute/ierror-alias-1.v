// A value of an alias or an enum whose methods implement IError returned
// from a function that returns a result of another type is its error, as
// with the official compiler.
module main

type ErrorCode = int

fn (value ErrorCode) msg() string {
	return 'code ${int(value)}'
}

fn (value ErrorCode) code() int {
	return int(value)
}

enum ErrorKind {
	failed = 9
}

fn (value ErrorKind) msg() string {
	return 'kind ${int(value)}'
}

fn (value ErrorKind) code() int {
	return int(value)
}

fn alias_error() !string {
	return ErrorCode(8)
}

fn enum_error() !int {
	return ErrorKind.failed
}

fn main() {
	v := alias_error() or { 'fallback ${err.msg()} ${err.code()}' }
	println(v)
	n := enum_error() or { err.code() }
	println(n)
}

// { dg-do run }
// { dg-output "fallback code 8 8(\r\n|\n|\r)9" }
