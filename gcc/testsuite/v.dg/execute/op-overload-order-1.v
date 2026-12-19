// As with the official compiler, the operands of an overloaded operator
// are evaluated from left to right: a place on the left is read before a
// call on the right changes it, also in compound assignments.
type Value = int | string

fn (a Value) - (_b Value) Value {
	return a
}

fn (a Value) + (b Value) Value {
	return b
}

fn change(mut v Value) Value {
	v = Value(3)
	return Value(2)
}

fn replace(mut xs []Value) Value {
	xs = [Value(9)]
	return Value(5)
}

struct Holder {
mut:
	value Value
}

fn mutate(mut h Holder) Value {
	h.value = Value(7)
	return Value(5)
}

fn main() {
	mut v := Value(1)
	diff := v - change(mut v)
	println(diff)
	println(v)
	mut r := [Value(1)]
	r[0] -= replace(mut r)
	println(r[0])
	mut h := Holder{
		value: Value(1)
	}
	h.value -= mutate(mut h)
	println(h.value)
	mut n := 4
	m := n + fn [mut n] () int {
		n = 100
		return 1
	}()
	println(m)
}

// { dg-output-file "op-overload-order-1.out" }
