// { dg-output-file "generic-fixed-infer-1.out" }
// Type parameters of `[]T` inferred from fixed arrays.
fn len_of[T](a []T) int {
	return a.len
}

fn sum_mut[T](mut a []T) T {
	mut s := T(0)
	for x in a {
		s += x
	}
	a[0] = s
	return s
}

fn main() {
	f := [1, 2, 3]!
	println(len_of(f))
	mut g := [u8(4), 5]!
	println(sum_mut(mut g))
	println(g)
}
