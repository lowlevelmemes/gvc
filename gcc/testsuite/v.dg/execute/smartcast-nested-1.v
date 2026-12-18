// Smart casts nest, as with the official compiler: an interface that a sum
// holds, and interfaces it implements, also of the elements of arrays and
// through a reference to a sum with a reference pattern.
interface Named {
	name() string
}

interface Identity {
	id() int
}

interface Kind {
	kind() string
}

struct One {
	n int
}

fn (v One) name() string {
	return 'one'
}

fn (v One) id() int {
	return v.n
}

fn (v One) kind() string {
	return 'k'
}

struct Two {}

fn (v Two) name() string {
	return 'two'
}

type Value = Named | int

fn levels(value Value) string {
	if value is Named {
		if value is Identity {
			n := value.id()
			if value is Kind {
				return value.kind() + n.str()
			}
			return 'no-kind'
		}
		return 'no-id ' + value.name()
	}
	return 'int'
}

struct RefVariant {
	value int
}

type RefSum = RefVariant | int

fn main() {
	println(levels(Value(Named(One{7}))))
	println(levels(Value(Named(Two{}))))
	println(levels(Value(3)))
	values := [Value(Named(One{3})), Value(12)]
	if values[0] is Named {
		println(values[0].name())
	}
	sum_ref := &RefSum(RefVariant{
		value: 7
	})
	if sum_ref is &RefVariant {
		println(sum_ref.value)
	}
}

// { dg-do run }
// { dg-output-file "smartcast-nested-1.out" }
