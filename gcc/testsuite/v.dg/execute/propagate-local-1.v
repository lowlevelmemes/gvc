// An option or a result that a local variable holds propagates out of any
// function with `?` or `!`, panicking in one that returns no option or
// result, as out of main, and turning none into an error in one that
// returns a result, as with the official compiler.

fn res(n int) !int {
	if n > 0 {
		return n
	}
	return error('bad')
}

fn a(x ?int) !int {
	y := x?
	return y
}

fn b(n int) ?int {
	r := res(n)
	y := r!
	return y
}

fn c(x ?int) int {
	y := x?
	return y + 1
}

struct Fields {
	n ?int
	s ?string
}

fn show[T](val T) {
	$for field in T.fields {
		value := val.$(field.name)
		$if field.is_option {
			println(value?.str())
		}
	}
}

fn main() {
	println(a(3) or { -1 })
	println(a(none) or {
		println(err)
		-2
	})
	println(b(4) or { -3 })
	println(b(0) or { -4 })
	println(c(5))
	show(Fields{ n: 1, s: 'two' })
}

// { dg-output-file "propagate-local-1.out" }
