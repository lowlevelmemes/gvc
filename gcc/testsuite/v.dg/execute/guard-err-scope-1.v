// As with the official compiler, a result guard that fails binds `err` in
// a plain else that follows it only: an else if, and what follows it, see
// what `err` is outside.
fn res(ok bool) !string {
	if ok {
		return 'value'
	}
	return error('failed')
}

fn opt(ok bool) ?string {
	if ok {
		return 'option'
	}
	return none
}

fn main() {
	if v := res(false) {
		println(v)
	} else {
		println('else: ${err}')
	}
	err := 'outer'
	if v := res(false) {
		println(v)
	} else if err == 'outer' {
		println('the condition sees the outer one')
	}
	n := 2
	if v := res(false) {
		println(v)
	} else if n == 1 {
		println('no')
	} else {
		println('last else: ${err}')
	}
	if v := res(false) {
		println(v)
	} else if w := opt(false) {
		println(w)
	} else {
		println('after an option guard: ${err}')
	}
	first, tag := if v := res(false) {
		v, 'result'
	} else if w := opt(true) {
		w, err
	} else {
		err, 'none'
	}
	println('${first} ${tag}')
}

// { dg-output-file "guard-err-scope-1.out" }
