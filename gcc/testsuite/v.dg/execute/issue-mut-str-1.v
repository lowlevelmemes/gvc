// The `&` that the official compiler shows for some `mut` parameters.
// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// { dg-output-file "issue-mut-str-1.out" }

fn a1(mut a []int) {
	println(a)
	println('${a}')
	println(a.str())
}

fn a2(mut a [2]int) {
	println(a)
	println(a.str())
}

fn a3(mut a map[string]int) {
	println(a)
	println(a.str())
}

fn main() {
	mut a := [1, 2]
	a1(mut a)
	mut b := [3, 4]!
	a2(mut b)
	mut d := {
		'a': 1
	}
	a3(mut d)
	for mut x in [[1]].clone() {
		println(x.str())
	}
}
