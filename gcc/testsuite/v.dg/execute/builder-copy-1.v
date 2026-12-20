// A builder that grows leaves its old storage to the copies that use it.
// { dg-do run }
// { dg-output-file "builder-copy-1.out" }

import strings

struct Holder {
mut:
	b strings.Builder
}

fn fill() [][]u8 {
	mut kept := [][]u8{}
	for i in 0 .. 200 {
		kept << []u8{len: 64, init: `0` + u8(i % 10)}
	}
	return kept
}

fn intact(kept [][]u8) bool {
	for i, k in kept {
		for ch in k {
			if ch != `0` + u8(i % 10) {
				return false
			}
		}
	}
	return true
}

fn grow(mut b strings.Builder, old []u8) string {
	b.write_string('y'.repeat(500))
	kept := fill()
	s := old.bytestr()
	assert intact(kept)
	return s
}

fn main() {
	mut a := Holder{
		b: strings.new_builder(64)
	}
	a.b.write_string('a'.repeat(60))
	mut c := a
	a.b.write_string('x'.repeat(200))
	mut kept := fill()
	c.b[0] = `!`
	println(intact(kept))
	println(c.b.bytestr())

	mut b := strings.new_builder(64)
	b.write_string('b'.repeat(60))
	f := fn [b] () string {
		return b.bytestr()
	}
	b.write_string('x'.repeat(200))
	kept = fill()
	println(f())

	mut p := strings.new_builder(64)
	p.write_string('p'.repeat(60))
	println(grow(mut p, p))
}
