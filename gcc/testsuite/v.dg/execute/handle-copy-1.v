// A copy of a command or of a mapping that was closed is closed too.
// { dg-do run }
// { dg-options "-Wno-deprecated-declarations" }
// { dg-output-file "handle-copy-1.out" }

import os

fn main() {
	mut c := os.start_new_command('echo one; echo two') or { panic(err) }
	mut d := c
	println(c.read_line())
	c.close()!
	println('[${d.read_line()}] ${d.eof}')
	d.close() or {}
	println(d.exit_code)

	path := os.join_path(os.temp_dir(), 'handle-copy-1.${os.getpid()}')
	mut m := os.mmap_create(path, 1 << 20)!
	println(m.len())
	mut n := *m
	m.close()
	mut kept := [][]u8{}
	for i in 0 .. 16 {
		kept << []u8{len: 1 << 20, init: u8(i)}
	}
	n.close() // Not the memory of KEPT.
	n.sync() or { println(err) }
	mut sum := 0
	for k in kept {
		sum += int(k[0]) + int(k[k.len - 1])
	}
	println('${n.len()} ${sum}')
	os.rm(path)!
}
