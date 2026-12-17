// In a function that returns !IError, as with the official V compiler, a
// call of error() and the err of an or block are failures, and other
// errors are successful payloads.
struct MyErr {
	detail string
}

fn (e MyErr) msg() string {
	return e.detail
}

fn (e MyErr) code() int {
	return 7
}

fn call_error() !IError {
	return error('from error()')
}

fn implicit_err() !IError {
	call_error() or { return err }
	return error('unreachable')
}

fn local_ierror() !IError {
	e := error('local')
	return e
}

fn concrete_into_ierror() !IError {
	return MyErr{'concrete'}
}

fn concrete_into_concrete() !MyErr {
	return MyErr{'concrete2'}
}

fn concrete_into_int() !int {
	return MyErr{'as error'}
}

fn main() {
	if v := call_error() {
		println('call_error: ok ${v.msg()}')
	} else {
		println('call_error: error ${err.msg()}')
	}
	if v := implicit_err() {
		println('implicit_err: ok ${v.msg()}')
	} else {
		println('implicit_err: error ${err.msg()}')
	}
	if v := local_ierror() {
		println('local_ierror: ok ${v.msg()}')
	} else {
		println('local_ierror: error ${err.msg()}')
	}
	if v := concrete_into_ierror() {
		println('concrete_into_ierror: ok ${v.msg()}')
	} else {
		println('concrete_into_ierror: error ${err.msg()}')
	}
	if v := concrete_into_concrete() {
		println('concrete_into_concrete: ok ${v.msg()}')
	} else {
		println('concrete_into_concrete: error ${err.msg()}')
	}
	if v := concrete_into_int() {
		println('concrete_into_int: ok ${v}')
	} else {
		println('concrete_into_int: error ${err.msg()}')
	}
}

// { dg-do run }
// { dg-output-file "ierror-payload-1.out" }
