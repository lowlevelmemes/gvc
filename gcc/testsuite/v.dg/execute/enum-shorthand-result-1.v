// An enum shorthand takes its enum from a result type too.
module main

enum Kind {
	a
	b
}

fn pick(n int) !Kind {
	if n < 0 {
		return error('neg')
	}
	return match n {
		0 { .a }
		else { .b }
	}
}

fn opt(n int) ?Kind {
	if n > 5 {
		return none
	}
	return .b
}

fn main() {
	println(pick(0)!)
	println(pick(3)!)
	println(opt(1)?)
	pick(-1) or { println(err) }
}

// { dg-output-file "enum-shorthand-result-1.out" }
