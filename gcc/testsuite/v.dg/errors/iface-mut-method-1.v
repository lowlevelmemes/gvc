// The methods of the `mut:` section of an interface are implemented with
// `mut` or reference receivers, as V's documentation has it.
module main

interface Bar {
mut:
	write(string) string
}

struct ByValue {}

fn (s ByValue) write(a string) string {
	return a
}

struct ByMut {}

fn (mut s ByMut) write(a string) string {
	return a
}

struct ByRef {}

fn (s &ByRef) write(a string) string {
	return a
}

fn use(mut b Bar) string {
	return b.write('x')
}

fn main() {
	mut v := ByValue{}
	mut m := ByMut{}
	mut r := ByRef{}
	println(use(mut v)) // { dg-error "'ByValue' does not implement interface 'Bar': method .write. must have a .mut. receiver" }
	println(use(mut m))
	println(use(mut r))
}
