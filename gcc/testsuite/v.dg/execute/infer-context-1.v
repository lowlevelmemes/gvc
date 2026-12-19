// { dg-do run }
// As with the official compiler, a generic call that is an argument takes the
// type arguments that its own arguments do not give from the parameter.

fn zero[T](flag bool) T {
	_ = flag
	return T{}
}

fn try_zero[T](fail bool) !T {
	if fail {
		return error('failed')
	}
	return T{}
}

fn id[T](value T) T {
	return value
}

fn second[T](first T, value T) T {
	_ = first
	return value
}

fn list[T](value T) []T {
	return [value]
}

fn nested[A, B](a A, b B) B {
	_ = a
	_ = b
	return id(id(zero(false)))
}

fn nested_list[A, B](a A, b B) []B {
	_ = a
	_ = b
	return list(zero(false))
}

fn nested_result[A, B](a A, b B) !B {
	_ = a
	_ = b
	return id(try_zero(false)!)
}

fn nested_or[A, B](a A, b B) B {
	_ = a
	_ = b
	return id(try_zero(true) or { b })
}

fn sibling[A, B](a A, b B) B {
	_ = a
	return second(id(b), zero(false))
}

fn leading[A, B](a A, b B) B {
	_ = a
	return second(zero(false), b)
}

fn main() {
	println('[${nested(1, 'b')}]')
	println(nested(1, 2.5))
	println(nested_list(1, 'b'))
	println(nested_result('a', 3)!)
	println(nested_or(1, 'b'))
	println(sibling('a', 5))
	println(leading(1, 'second'))
}

// { dg-output-file "infer-context-1.out" }
