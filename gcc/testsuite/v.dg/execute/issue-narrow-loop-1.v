// { dg-do run }
// { dg-options "-fv-issue-compatible" }
// { dg-output-file "issue-narrow-loop-1.out" }
// Narrowed references to aliases of sums that loops change print whole.

type Value = int | string
type Named = Value

fn main() {
	mut l := [&Named(Value(int(5)))]
	for mut a in l {
		if mut a is int {
			println(a)
		}
		match mut a {
			int { println(a) }
			else {}
		}
	}
	mut s := [&Named(Value('x'))]
	for mut a in s {
		if mut a is string {
			println(a)
		}
	}
	mut z := &Named(Value(int(0)))
	if mut z is int {
		println(z)
		println('${z}')
	}
}
