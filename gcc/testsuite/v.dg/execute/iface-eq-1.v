// As with the official compiler, interface values are equal when they hold
// values of the same type that are equal, and a literal that an interface
// holds is of its default type.
interface Value {}

struct P {
	x int
}

fn main() {
	a := Value(7)
	b := Value(7)
	println(a == b)
	println(a == Value(8))
	println(a == 7)
	println(a is int)
	println(Value('hi') == Value('hi'))
	println(Value('hi') == a)
	println(Value(P{1}) == Value(P{1}))
	arr := [Value(1), Value('x')]
	println(Value(1) in arr)
	println(arr == [Value(1), Value('x')])
	f := Value(2.5)
	println(f is f64)
}

// { dg-do run }
// { dg-output-file "iface-eq-1.out" }
