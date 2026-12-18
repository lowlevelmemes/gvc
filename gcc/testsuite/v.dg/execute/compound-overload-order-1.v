// { dg-do run }
// { dg-output-file "compound-overload-order-1.out" }

// The left operand of an overloaded operator of a compound assignment to
// an element is read before the value given it is evaluated, as with the
// official compiler, but for numbers after.
struct RefPower {
	value int
}

fn (left &RefPower) + (right &RefPower) RefPower {
	return RefPower{left.value + right.value}
}

struct V {
	value int
}

fn (left V) + (right V) V {
	return V{left.value + right.value}
}

fn grow(mut values []RefPower) RefPower {
	values[0] = RefPower{10}
	values << RefPower{7}
	return RefPower{2}
}

fn grow_v(mut values []V) V {
	values[0] = V{10}
	values << V{7}
	return V{2}
}

fn grow_i(mut values []int) int {
	values[0] = 10
	values << 7
	return 2
}

fn main() {
	mut a := [RefPower{3}]
	a[0] += grow(mut a)
	println(a)
	mut b := [V{3}]
	b[0] += grow_v(mut b)
	println(b)
	mut c := [3]
	c[0] += grow_i(mut c)
	println(c)
}
