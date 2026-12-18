// An option or a result that fails in main panics as with the official
// compiler: `option not set ()`, or the error's message, without its code.
module main

import os

fn fails() !int {
	return error_with_code('boom', 3)
}

fn main() {
	if os.args.len > 5 {
		println(fails()!)
	}
	a := ?int(none)
	println(a?)
}

// { dg-do run }
// { dg-shouldfail "propagation" }
// { dg-output "V panic: option not set \\(\\)(\r\n|\n|\r)     at: \[^\r\n\]*propagate-main-1.v:16 in main.main\\(\\)" }
