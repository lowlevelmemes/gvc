// The official compiler knows the type of C.errno in a string, unlike those
// of other names of C.
// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// { dg-output-file "issue-c-errno-1.out" }
fn main() {
	println('${C.errno} ${C.errno + 1}')
}
