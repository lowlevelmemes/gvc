fn parse_age(s string) int {
	defer {
		if msg := recover() {
			eprintln('invalid age ${s}: ${msg}')
		}
	}
	age := s.int()
	if age < 0 {
		panic('negative age')
	}
	return age
}

fn inner(a []int, i int) int {
	defer {
		println('inner defer runs')
	}
	return a[i]
}

fn middle(a []int, i int) int {
	defer {
		println('middle defer runs')
	}
	return inner(a, i) * 2
}

fn safe_index(a []int, i int) int {
	defer {
		if msg := recover() {
			println('recovered: ${msg}')
		}
	}
	return middle(a, i)
}

fn no_recover_outside() ?string {
	return recover()
}

fn helper_recover() {
	// Not directly in a defer of the panicking frame: returns none.
	if _ := recover() {
		println('helper should not recover')
	}
}

fn nested_call() int {
	defer {
		helper_recover()
	}
	defer {
		if m := recover() {
			println('direct recover: ${m}')
		}
	}
	panic('boom')
}

fn normal_defer_no_panic() int {
	defer {
		if _ := recover() {
			println('should not happen')
		} else {
			println('no panic in progress')
		}
	}
	return 7
}

struct Point {
	x int
}

fn ret_struct() Point {
	defer {
		_ := recover()
	}
	panic('struct')
}

fn main() {
	println(parse_age('42'))
	println(parse_age('-1'))
	println(safe_index([1, 2, 3], 1))
	println(safe_index([1, 2, 3], 10))
	println(no_recover_outside() or { 'none outside' })
	println(nested_call())
	println(normal_defer_no_panic())
	println(ret_struct())
	println('end')
}

// { dg-do run }
// { dg-output-file "recover.out" }
