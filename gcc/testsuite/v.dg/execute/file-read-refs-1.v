// What is read from a file does not become references, nor bools other than
// true and false.
// { dg-do run }

import os

struct Plain {
mut:
	n i32
	b bool
	c [3]bool
	f f64
}

struct Refs {
mut:
	n int
	s string
}

struct Outer {
	p &Plain = unsafe { nil }
}

fn main() {
	path := os.join_path(os.temp_dir(), 'gvc-file-read-refs-${os.getpid()}')
	defer {
		os.rm(path) or {}
	}
	os.write_file_array(path, []u8{len: 256, init: u8(0x22)})!
	mut f := os.open(path)!
	defer {
		f.close()
	}
	p := f.read_raw[Plain]()!
	assert p.n == 0x22222222
	assert p.b && int(p.b) == 1
	for x in p.c {
		assert int(x) == 1
	}
	mut q := Plain{}
	f.read_struct(mut q)!
	assert q.b && int(q.b) == 1
	if r := f.read_raw[Refs]() {
		panic('read ${r.n}')
	} else {
		assert err.msg().contains('would have references')
	}
	mut r := Refs{1, 'x'}
	f.read_struct(mut r) or { assert err.msg().contains('would have references') }
	assert r == Refs{1, 'x'}
	if o := f.read_raw_at[Outer](0) {
		panic('read ${voidptr(o.p)}')
	}
	bools := os.read_file_array[bool](path)
	assert bools.len == 256
	for b in bools {
		assert int(b) == 1
	}
	assert os.read_file_array[u16](path)[5] == 0x2222
}
