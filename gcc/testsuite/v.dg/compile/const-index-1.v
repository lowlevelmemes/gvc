// An index that is a constant of another module, mod.name, is an index and
// not generic arguments, as types are capitalized, also before a brace.
module main

import ccidx

fn main() {
	mut t := ccidx.Termios{}
	c := u8(3)
	if c == t.c_cc[ccidx.vintr] {
		println('equal')
	}
}
