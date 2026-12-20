// As the official compiler, refuse functions with a result whose end may be
// reached.
enum Color {
	red
	green
}

type Sum = int | string

@[noreturn]
fn die() {
	exit(3)
}

fn none_at_all(n int) string { // { dg-error "missing return at end of function 'none_at_all'" }
	println(n)
}

fn in_if(n int) &int { // { dg-error "missing return at end of function 'in_if'" }
	if n > 0 {
		v := 7
		return &v
	}
}

fn in_loop(n int) string { // { dg-error "missing return at end of function 'in_loop'" }
	for i in 0 .. n {
		if i == 3 {
			return 'x'
		}
	}
}

fn after_break(n int) string { // { dg-error "missing return at end of function 'after_break'" }
	for {
		if n == 3 {
			return 'x'
		}
		break
	}
}

fn break_in_or(ch chan int) string { // { dg-error "missing return at end of function 'break_in_or'" }
	for {
		v := <-ch or { break }
		println(v)
	}
}

fn get(n int) ?string {
	if n > 5 {
		return none
	}
	return 'x'
}

// This the official compiler accepts, though the block is not always run.
fn in_or(n int) string { // { dg-error "missing return at end of function 'in_or'" }
	s := get(n) or { return 'none' }
	println(s)
}

fn branches(n int) int {
	if n > 0 {
		return 1
	} else {
		return 2
	}
}

fn by_enum(c Color) int {
	match c {
		.red { return 1 }
		.green { return 2 }
	}
}

fn by_sum(s Sum) int {
	match s {
		int { return 1 }
		string { return 2 }
	}
}

fn endless(n int) int {
	for {
		if n > 0 {
			return 1
		}
	}
}

fn panics(n int) int {
	if n > 0 {
		return 1
	}
	panic('x')
}

fn dies(n int) int {
	if n > 0 {
		return 1
	}
	die()
}

fn in_unsafe(n int) int {
	unsafe {
		return n
	}
}

fn compile_time() int {
	$if linux {
		return 1
	} $else {
		return 2
	}
}

fn only_error(n int) ! {
	if n > 5 {
		return error('x')
	}
}

fn locked(shared s []int) int {
	rlock s {
		return s.len
	}
}

fn main() {
	f := fn (n int) []string { // { dg-error "missing return at the end of an anonymous function" }
		if n > 5 {
			return ['a']
		}
	}
	println(f(1).len)
}
