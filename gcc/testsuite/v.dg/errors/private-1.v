// What a module keeps private is not used from outside, as its own code relies
// on that: functions, methods, fields, constants and types, also through
// aliases, embedded structs, interfaces and reflection.
// { dg-do compile }

import os
import sync
import strings
import time

type MyFile = os.File

struct Wrapped {
	sync.Mutex
	name string
}

interface Filler {
mut:
	fill(ptr voidptr, n int) !int
}

fn main() {
	mut f := os.open('x') or { return }
	mut x := 5
	f.fill(voidptr(&x), 100) or {} // { dg-error "method 'os.File.fill' is private" }
	g := f.fill // { dg-error "method 'os.File.fill' is private" }
	h := os.open_fd('x', 0, 0, 'x')! // { dg-error "function 'os.open_fd' is private" }
	a := Filler(f) // { dg-error "method .fill. is private to module .os." }
	mut m := MyFile(f)
	m.fill(voidptr(&x), 100) or {} // { dg-error "method 'os.File.fill' is private" }
	unsafe {
		f.fill(voidptr(&x), 100) or {} // { dg-error "method 'os.File.fill' is private" }
	}
	b := strings.new_builder(5)
	println(b.fits(3)) // { dg-error "method 'strings.Builder.fits' is private" }
	spawn f.set_eof(true) // { dg-error "method 'os.File.set_eof' is private" }
	_ = time.Time{}
}
