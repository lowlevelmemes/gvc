// `string{}`, also as `T{}` of a generic T, is the empty string, whose
// bytes are there, as with the official compiler.
module main

fn make[T]() T {
	return T{}
}

fn main() {
	s := make[string]()
	println(s.len)
	println(unsafe { s.str != nil })
	println(s + 'x')
	t := string{}
	println(t == '')
	println(unsafe { t.str != nil })
}

// { dg-do run }
// { dg-output-file "empty-string-lit-1.out" }
