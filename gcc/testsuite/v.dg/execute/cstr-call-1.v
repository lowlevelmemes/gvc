// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// The official compiler takes a C string literal that is called for the string.

fn main() {
	println(c'hello'())
	s := c'hi'()
	println(s.len)
	println(typeof(s).name)
}

// { dg-output-file "cstr-call-1.out" }
