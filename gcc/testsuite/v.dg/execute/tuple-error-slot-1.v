// As with the official compiler, `error(...)` among the several values
// of a branch, where a result of an IError is expected, is the error of
// the result, also in parentheses or as the value of an unsafe block, as
// in a return of that result alone, while another IError is its payload,
// also an `err` that the unsafe block declares, and so is `error(...)`
// among several values returned.
fn ierror_value() IError {
	return error('payload')
}

fn wrapped() (int, !IError) {
	return 1, ierror_value()
}

fn failing() (int, !IError) {
	return 3, error('returned')
}

fn block() !IError {
	return unsafe { error('returned block') }
}

fn outer_failure() !IError {
	return error('outer failure')
}

fn local_err() !IError {
	outer_failure() or {
		return unsafe {
			_, err := 1, error('local payload')
			err
		}
	}
	return error('unreachable')
}

fn main() {
	for flag in [true, false] {
		_, a := match flag {
			true { wrapped() }
			else { 2, error('boom') }
		}
		if got := a {
			println('payload ${got.msg()}')
		} else {
			println('failure ${err.msg()}')
		}
		_, b := match flag {
			true { wrapped() }
			else { 2, (error('paren')) }
		}
		if got := b {
			println('payload ${got.msg()}')
		} else {
			println('failure ${err.msg()}')
		}
		_, c := match flag {
			true { wrapped() }
			else { 2, unsafe { error('block') } }
		}
		if got := c {
			println('payload ${got.msg()}')
		} else {
			println('failure ${err.msg()}')
		}
	}
	if got := block() {
		println('payload ${got.msg()}')
	} else {
		println('failure ${err.msg()}')
	}
	if got := local_err() {
		println('payload ${got.msg()}')
	} else {
		println('failure ${err.msg()}')
	}
	_, d := failing()
	if got := d {
			println('payload ${got.msg()}')
		} else {
			println('failure ${err.msg()}')
		}
}

// { dg-output-file "tuple-error-slot-1.out" }
