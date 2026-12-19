// Where the official compiler shows a `mut` fixed array as a reference.
// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// { dg-output-file "issue-mut-fixed-str-1.out" }

fn f(mut a [2]int) {
	println(a)
	print(a)
	println('')
	println('${a}')
	println('${a} x')
	println(a.str())
	s := a.str() + '!'
	println(s)
	assert '${a}' == '[3, 4]'
}

fn main() {
	mut b := [3, 4]!
	f(mut b)
}
