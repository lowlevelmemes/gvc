// print_backtrace prints the stack to the standard error, innermost
// frame first, and the program goes on.
module main

@[noinline]
fn inner() {
	print_backtrace()
	println('after')
}

fn main() {
	inner()
}

// { dg-do run }
// { dg-output "inner\\(\\).*\nafter(\r\n|\n|\r)" }
