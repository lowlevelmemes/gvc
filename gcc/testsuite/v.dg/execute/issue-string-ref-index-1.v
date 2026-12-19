// The official compiler lets safe code index a `&string` parameter.
// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// { dg-output-file "issue-string-ref-index-1.out" }

fn param(s &string) string {
	return s[1]
}

fn main() {
	mut a := ['abc', 'de']
	println(param(unsafe { &string(a.data) }))
}
