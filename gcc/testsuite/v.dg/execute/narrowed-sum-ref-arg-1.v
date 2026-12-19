// As with the official compiler, a value that a smart cast narrows, passed
// where a reference to its declared sum type is expected, is passed whole.
struct Small {
	value int
}

struct Wide {
	padding [3]i64
	value   int
}

type Sum = Small | Wide

fn sum_value(value &Sum) int {
	return match value {
		Small { value.value + 100 }
		Wide { value.value + 200 }
	}
}

fn replace(mut value Sum) {
	value = Small{99}
}

fn main() {
	mut values := [Sum(Wide{
		value: 8
	})]
	if values[0] is Wide {
		println(sum_value(values[0]))
		replace(mut values[0])
	}
	println(sum_value(values[0]))
	mut one := Sum(Wide{
		value: 5
	})
	if one is Wide {
		println(sum_value(one))
	}
}

// { dg-output-file "narrowed-sum-ref-arg-1.out" }
