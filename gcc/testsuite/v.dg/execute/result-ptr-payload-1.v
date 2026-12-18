// { dg-do run }
// { dg-output-file "result-ptr-payload-1.out" }

struct PayloadError {
	value int
}

fn (e PayloadError) msg() string {
	return 'payload error'
}

fn (e PayloadError) code() int {
	return e.value
}

type VoidAlias = voidptr

type ErrPtr = &PayloadError

// A reference to an error is the payload of a result of a voidptr, to
// which it is assignable.
fn raw() !voidptr {
	return &PayloadError{
		value: 41
	}
}

fn aliased() !VoidAlias {
	return &PayloadError{
		value: 42
	}
}

fn pointer_alias() !voidptr {
	v := ErrPtr(&PayloadError{
		value: 43
	})
	return v
}

// Otherwise, it is the error.
fn value_failure() !voidptr {
	return PayloadError{}
}

fn unrelated_failure() !&int {
	return &PayloadError{
		value: 7
	}
}

fn main() {
	r := raw() or { panic(err) }
	println(unsafe { (&PayloadError(r)).value })
	a := aliased() or { panic(err) }
	println(unsafe { (&PayloadError(a)).value })
	p := pointer_alias() or { panic(err) }
	println(unsafe { (&PayloadError(p)).value })
	if _ := value_failure() {
		println('success')
	} else {
		println(err.msg())
	}
	if _ := unrelated_failure() {
		println('success')
	} else {
		println('${err.msg()} ${err.code()}')
	}
}
