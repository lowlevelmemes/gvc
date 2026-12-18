// As with the official compiler, a reference to a function prints as the
// function's type.
module main

fn foo() {}

fn bar(a int) string {
	return a.str()
}

fn main() {
	println('${&foo}')
	println(&bar)
	f := &foo
	println(f)
}

// { dg-do run }
// { dg-output "fn \\(\\)(\r\n|\n|\r)fn \\(int\\) string(\r\n|\n|\r)fn \\(\\)" }
