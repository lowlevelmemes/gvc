// As with the official compiler, none is an IError where one is expected:
// an error whose message is empty, which prints as `none` and is `none`
// to `is`.  An interface value that holds nothing prints as `nil`.
interface Named {
	name() string
}

struct Holder {
	err IError
	n   Named
}

fn get() IError {
	return none
}

fn check(e IError) string {
	if e !is none {
		return 'error: ${e}'
	}
	return 'no error'
}

fn main() {
	e := get()
	println(e)
	println('[${e.msg()}] ${e.code()}')
	println(e is None__)
	println(e is none)
	x := IError(none)
	println(x)
	println(check(x))
	println(check(error('bad')))
	mut errs := []IError{}
	errs << IError(none)
	errs << error_with_code('detail', 37)
	println(errs)
	h := unsafe { Holder{} }
	println(h)
	println(h.err)
	println('${h.err}')
	println(h.err.str())
	println([h.err])
	println(h.n)
	println(h.err is None__)
	println(h.err is none)
}

// { dg-do run }
// { dg-output-file "none-ierror-1.out" }
