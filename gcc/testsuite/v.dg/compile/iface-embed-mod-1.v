// An interface may embed the interfaces of other modules, named by their
// modules, as with the official compiler.
module main

import iface_embed_1.ra
import iface_embed_1.wa

pub interface ReaderWriter {
	wa.Writer
	ra.Reader
}

struct Thing {}

fn (t Thing) read(name string) string {
	return 'read ${name}'
}

fn (t Thing) write(name string) string {
	return 'wrote ${name}'
}

fn main() {
	rw := ReaderWriter(Thing{})
	println(rw.read('a') + rw.write('b'))
}

// { dg-do compile }
