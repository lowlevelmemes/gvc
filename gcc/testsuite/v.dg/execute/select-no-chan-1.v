// A select without channel branches waits for its timeout, or takes its
// else, as with the official compiler.
module main

import time

fn main() {
	mut sel := 0
	select {
		10 * time.millisecond {
			sel = 1
		}
	}
	println(sel)
	select {
		else {
			sel = 2
		}
	}
	println(sel)
	ok := select {
		5 * time.millisecond {
			sel = 3
		}
	}
	println('${ok} ${sel}')
}

// { dg-output-file "select-no-chan-1.out" }
