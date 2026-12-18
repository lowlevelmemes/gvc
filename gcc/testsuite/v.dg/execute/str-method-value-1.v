// As with the official compiler, the str() of a number, which gvc gives
// it, is a method value too.
module main

fn call_s(f fn () string) string {
	return f()
}

fn main() {
	x := 7
	f := x.str
	println(f())
	println(call_s(int(8).str))
	r := `z`
	g := r.str
	println(g())
	fl := 1.5
	println(call_s(fl.str))
	b := true
	println(call_s(b.str))
}

// { dg-do run }
// { dg-output "7(\r\n|\n|\r)8(\r\n|\n|\r)z(\r\n|\n|\r)1.5(\r\n|\n|\r)true" }
