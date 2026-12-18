// Interpolation formats as with the official compiler: a width below zero
// aligns to the left, strings take the columns that they show, `p` and
// voidptrs give addresses without 0x, a reference to an option shows it,
// a `mut n &int` parameter and a numeric format of a reference to a
// number use the number.
fn mut_ref(mut n &int) string {
	return '${n}'
}

fn opt_ref(val ?int) string {
	return '${&val}'
}

fn main() {
	name := 'abc'
	w := -6
	println('>${name:(w)}<')
	m := 'Москва́'
	println(':${m:7}:')
	vp := voidptr(u64(0xcbf6efc7))
	println('${vp:p}|${vp:12}|')
	mut count := 10
	println(mut_ref(mut &count))
	r := &count
	println('${r:x}')
	println(opt_ref(42))
	println(opt_ref(none))
}

// { dg-do run }
// { dg-output-file "interp-format-2.out" }
