// { dg-do run }
// { dg-output-file "array-drop-offset-1.out" }

import strings

fn main() {
	// drop() and pop_left() start the array further on in its storage.
	mut a := [1, 2, 3, 4, 5, 6]
	b := a
	a.drop(2)
	println('${a} ${a.len} ${a.cap} ${a.offset}')
	x := a.pop_left()
	println('${x} ${a} ${a.len} ${a.cap} ${a.offset}')
	// Which a copy made before keeps seeing whole.
	println(b)
	// Growing starts it over in storage of its own.
	a << 7
	println('${a} ${a.offset}')
	mut c := [u8(1), 2, 3]
	c.drop(10)
	println('${c} ${c.len} ${c.cap} ${c.offset}')
	c << 9
	println(c)
	// An array that no slice shares frees its old storage when it grows.
	mut d := 'old data'.bytes()
	unsafe { d.flags.set(.noslices) }
	d.drop(4)
	d << ' new'.bytes()
	println(d.bytestr())
	// As builders are.
	mut sb := strings.new_builder(4)
	println(sb.flags.has(.noslices))
	sb.write_string('hello world')
	println(sb.str())
	sb.write_string('abc')
	plain := unsafe { sb.reuse_as_plain_u8_array() }
	println(plain.flags.has(.noslices))
	println(plain.bytestr())
}
