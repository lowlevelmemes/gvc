// { dg-do run }
// { dg-shouldfail "panic" }
// Elements of `...args` that do not fit the parameters panic where the call is
// made, where the official compiler passes zeros.

fn baz(s string) string {
	return '[${s}]'
}

fn bad[T](args ...T) string {
	return baz(...args)
}

fn main() {
	println(bad('a'))
	println(bad(3))
}

// { dg-output "V panic: array decompose: elements of type int for a parameter of type string" }
