// See propagate-main-1.v.
module main

fn fails() !int {
	return error_with_code('boom', 3)
}

fn main() {
	println(fails()!)
}

// { dg-do run }
// { dg-shouldfail "propagation" }
// { dg-output "V panic: boom(\r\n|\n|\r)     at: \[^\r\n\]*propagate-main-2.v:9 in main.main\\(\\)" }
