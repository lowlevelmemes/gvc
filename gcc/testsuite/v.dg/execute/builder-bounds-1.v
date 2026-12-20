// The methods of strings.Builder that read it check that they read what it has.
// { dg-do run }
// { dg-output-file "builder-bounds-1.out" }

import strings

fn check(name string, f fn (mut strings.Builder)) {
	defer {
		if msg := recover() {
			println('${name}: ${msg}')
		}
	}
	mut b := strings.new_builder(16)
	b.write_string('abcdef')
	f(mut b)
	println('${name}: no panic')
}

fn main() {
	check('byte_at', fn (mut b strings.Builder) {
		println(b.byte_at(5))
		println(b.byte_at(1000000))
	})
	check('negative byte_at', fn (mut b strings.Builder) {
		println(b.byte_at(-1))
	})
	check('spart', fn (mut b strings.Builder) {
		println(b.spart(2, 4))
		println(b.spart(2, 5))
	})
	check('long spart', fn (mut b strings.Builder) {
		println(b.spart(1, max_int))
	})
	check('last_n', fn (mut b strings.Builder) {
		println(b.last_n(3))
		println(b.last_n(-3))
	})
	check('cut_last', fn (mut b strings.Builder) {
		println(b.cut_last(2))
		println(b.cut_last(5))
	})
	check('after', fn (mut b strings.Builder) {
		println(b.after(4))
		println(b.after(-4))
	})
}
