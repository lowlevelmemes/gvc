// A reference to a result or an option of T is a result or an option of
// a reference to T: to what it holds, or its error or none, as with the
// official compiler.

fn get(fail bool) !string {
	if fail {
		return error_with_code('missing', 37)
	}
	return 'present'
}

fn text(fail bool) (int, !string) {
	return 1, get(fail)
}

fn initial() (int, !&string) {
	mut s := 'initial'
	return 0, &s
}

fn maybe(present bool) ?int {
	return if present { 5 } else { none }
}

fn main() {
	for fail in [false, true] {
		_, mut value := text(fail)
		_, mut result := initial()
		result = &value
		if pointer := result {
			println(*pointer)
		} else {
			println('${err.msg()} ${err.code()}')
		}
	}
	for present in [true, false] {
		mut o := maybe(present)
		mut r := ?&int(none)
		r = &o
		if p := r {
			println(*p)
		} else {
			println('none')
		}
	}
}

// { dg-output-file "result-ref-1.out" }
