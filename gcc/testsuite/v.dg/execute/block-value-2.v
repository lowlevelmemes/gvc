// { dg-do run }
// { dg-output-file "block-value-2.out" }
// Blocks that need no value, as nothing uses it or they leave the code.

struct Aa {
mut:
	l []int
}

fn opt(n int) ?int {
	return if n > 0 { n } else { none }
}

fn res() !int {
	return error('e')
}

@[noreturn]
fn die() {
	println('died')
	exit(0)
}

fn leaves(n int) int {
	a := opt(n) or {
		if n == 0 {
			return -1
		} else {
			return -2
		}
	}
	b := opt(a) or {
		unsafe {
			return -3
		}
	}
	for i in 0 .. 3 {
		c := opt(i - 1) or { continue }
		if c == 1 {
			return b + c
		}
	}
	d := opt(5) or {
		for {
		}
	}
	return d
}

fn main() {
	opt(0) or { println('a') }
	res() or { println(err) }
	opt(0) or {}
	res() or {
		if arguments().len > 5 {
			opt(0) or { println('b') }
		}
	}
	res() or { opt(0) or { println('c') } }
	shared s := Aa{[1, 2, 3]}
	lock s {
		if s.l.len > 2 {
			s.l.pop()
		} else {
			println('x')
		}
	}
	rlock s {
		println(s.l)
	}
	println(leaves(0))
	println(leaves(-5))
	println(leaves(7))
	x := opt(0) or { die() }
	println(x)
}
