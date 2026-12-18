// In strictly conforming mode, a method of the `mut:` section of an
// interface may have any receiver, as with the official compiler.
// { dg-options "-fv-strictly-conforming" }
module main

interface Bar {
mut:
	write(string) string
}

struct ByValue {
	tag string
}

fn (s ByValue) write(a string) string {
	return s.tag + a
}

fn use(mut b Bar) string {
	return b.write('x')
}

fn main() {
	mut v := ByValue{'v:'}
	println(use(mut v))
	mut b := Bar(v)
	println(b.write('y'))
}

// { dg-do run }
// { dg-output "v:x(\r\n|\n|\r)v:y" }
