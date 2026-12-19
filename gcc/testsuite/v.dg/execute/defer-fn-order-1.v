// defer(fn) blocks run once for each time that they are registered, before the
// defers of the function body.
// { dg-do run }
// { dg-output-file "defer-fn-order-1.out" }

fn order() {
	defer { println('d1') }
	defer(fn) { println('f1') }
	if true {
		defer(fn) { println('f2') }
		defer { println('inner') }
	}
	defer { println('d2') }
	defer(fn) { println('f3') }
	println('body')
}

fn early(n int) {
	defer { println('d1') }
	if n == 0 {
		return
	}
	defer(fn) { println('f1') }
	if n == 1 {
		return
	}
	for i in 0 .. n {
		if i == 1 {
			defer(fn) { println('f2') }
		}
		defer(fn) { println('f3') }
	}
	defer { println('d2') }
}

fn value(n int) int {
	mut x := n
	for _ in 0 .. 2 {
		defer(fn) {
			x++
			println('x ${x}')
		}
	}
	return x
}

fn mixed() {
	for i in 0 .. 2 {
		if i == 0 {
			defer(fn) { println('a') }
		} else {
			defer(fn) { println('b') }
		}
		defer(fn) { println('c') }
	}
}

fn main() {
	order()
	for n in 0 .. 4 {
		println('early ${n}')
		early(n)
	}
	println(value(5))
	mixed()
}
