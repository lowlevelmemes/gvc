// A type of a module is named with the last part of the module's path, as
// the official compiler names it at run time, in typeof() and when it
// prints values: inner.Entry for a type of qualname_1.inner.
module main

import qualname_1.inner

fn main() {
	mut n := 0
	n = inner.Entry{} // { dg-error "'inner.Entry'" }
	println(n)
}
