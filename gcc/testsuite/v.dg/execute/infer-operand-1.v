// { dg-do run }
// As with the official compiler, a call of a generic function that is an
// operand takes the type arguments that its own arguments do not give from the
// other operand, or from what is expected of the operation.

fn value[T]() T {
	$if T is f64 {
		return T(1.5)
	} $else $if T is u64 {
		return T(0x1_0000_0007)
	} $else $if T is string {
		return T('c')
	} $else $if T is bool {
		return T(false)
	} $else {
		return T(7)
	}
}

fn add[A, B](a A, b B) B {
	_ = a
	return value() + b
}

fn sub[A, B](a A, b B) B {
	_ = a
	return b - value()
}

fn neg[A, B](a A, b B) B {
	_ = a
	_ = b
	return -value()
}

fn inv[A, B](a A, b B) B {
	_ = a
	_ = b
	return ~value()
}

fn shl[A, B](a A, b B) B {
	_ = a
	return value() << b
}

fn shift_count[A, B](a A, b B) B {
	_ = a
	return b << value()
}

fn less[A, B](a A, b B) bool {
	_ = b
	return value() < a
}

fn not[A](a A) bool {
	_ = a
	return !value()
}

fn or_[A, B](a A, b B) bool {
	_ = a
	return b || value()
}

fn is_ptr[T](x T) string {
	return typeof[T]().name
}

fn main() {
	println(add(1, f64(2)))
	println(add(1, 'b'))
	println(sub(1, f64(2)))
	println(neg(1, f64(0)))
	println(inv(1, u64(0)) == ~u64(0x1_0000_0007))
	println(shl(1, u64(1)))
	println(shift_count(1, u64(1)))
	println(less(8, ''))
	println(not(1))
	println(or_(1, false))
	println(is_ptr(unsafe { nil }))
}

// { dg-output-file "infer-operand-1.out" }
