// As with the official compiler, a test may call the private method get()
// of arrays: a.get(i) is the element i, or none where there is none, as an
// option of the element, or the element itself where it is an option.
fn maybe_text(ok bool) ?string {
	if ok {
		return 'hello'
	}
	return none
}

fn test_array_get() {
	a := [12.5, 6.5, -17.25]
	mut res := []f64{}
	for i in [1, 4, -1] {
		if x := a.get(i) {
			res << x
		} else {
			res << -23.0
		}
	}
	assert res == [6.5, -23.0, -23.0]
	arr := [maybe_text(true), maybe_text(false)]
	assert (arr.get(0) or { 'fallback' }) == 'hello'
	assert (arr.get(1) or { 'fallback' }) == 'fallback'
	assert (arr.get(99) or { 'fallback' }) == 'fallback'
	assert typeof(a.get(0)).name == '?f64'
	println('ran')
}

// { dg-do run }
// { dg-options "-fv-test" }
// { dg-output "ran" }
