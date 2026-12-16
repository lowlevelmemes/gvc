fn read() int {
	defer {
		println('deferred in read')
	}
	println('reading')
	return 42
}

fn main() {
	defer {
		println('Program finish.')
	}
	println('Loop start.')
	for i in 1 .. 4 {
		defer {
			println('Deferred execution for ${i}. Defer 1.')
		}
		defer {
			println('Deferred execution for ${i}. Defer 2.')
		}
		println('Loop iteration: ${i}')
	}
	println('Loop done.')
	println(read())
	if true {
		defer(fn) {
			println('at function end')
		}
		println('inner block')
	}
	println('after block')
}

// { dg-do run }
// { dg-output-file "defer.out" }
