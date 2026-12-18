// The official compiler takes `or {}`, `!` and `?` after a slice and makes
// nothing of them: the slice is the same.
fn get(a []int, i int, j int) ![]int {
	return a[i..j]!
}

fn main() {
	a := [10, 20, 30]!
	m := a[1..3]!
	println(typeof(m).name)
	println(m)
	d := [1, 2, 3]
	n := d[0..2] or { [5] }
	println(n)
	println(get(d, 1, 3) or { [9] })
	s := 'hello'
	o := s[1..3]!
	println(o)
}

// { dg-do run }
// { dg-output-file "slice-or-1.out" }
