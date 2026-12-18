// As with the official compiler, ** binds tighter than a sign or ~.
module main

fn main() {
	println(-2 ** 2)
	println(+2 ** 3)
	println(~2 ** 2)
	println((-2) ** 2)
	x := 3
	println(-x ** 2)
}

// { dg-do run }
// { dg-output "-4(\r\n|\n|\r)8(\r\n|\n|\r)-5(\r\n|\n|\r)4(\r\n|\n|\r)-9" }
