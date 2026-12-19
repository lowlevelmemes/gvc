// As with the official compiler, a module finds the modules beside it in its
// project before those of the library, but the library does not find the
// program's: lookup_2.app.reader's math is lookup_2.app.math, and
// libv's os still uses libv's math.
module main

import lookup_2.app.reader
import os

fn main() {
	println(reader.read())
	println(os.getpid() > 0)
}

// { dg-do compile }
