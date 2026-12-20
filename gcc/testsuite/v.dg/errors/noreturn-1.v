// @[noreturn] functions do not return, as the official compiler has it.
@[noreturn]
fn returns() { // { dg-error "functions cannot use return statements" }
	return
}

@[noreturn]
fn ends() { // { dg-error "functions should end with a call to another '@.noreturn.' function, or with an infinite 'for \\{\\}' loop" }
	println('x')
}

@[noreturn]
fn may_end(n int) { // { dg-error "functions should end with a call" }
	if n > 0 {
		exit(1)
	}
}

@[noreturn]
fn breaks() { // { dg-error "functions should end with a call" }
	for {
		break
	}
}

@[noreturn]
fn recovers() { // { dg-error "a '@.noreturn.' function cannot recover from panics, as it then returns" }
	defer {
		recover()
	}
	panic('x')
}

@[noreturn]
fn loops() {
	for {}
}

@[noreturn]
fn calls(n int) {
	if n > 0 {
		panic('x')
	} else {
		loops()
	}
}

fn main() {
	calls(1)
}
