// As with the official compiler, an if whose branches give a sum type and
// variants of it gives the sum type, and so does one whose branches give
// an interface and types that implement it the interface.
type Value = []int | int

struct A {
	n int
}

struct B {
	s string
}

type AB = A | B

fn pick(n int, ab AB) AB {
	r := if n == 0 {
		A{1}
	} else if n == 1 {
		ab
	} else {
		B{'b'}
	}
	return r
}

interface Anything {}

fn clone_if_array(value Anything) Anything {
	result := if value is []int { value.clone() } else { value }
	return result
}

fn main() {
	for value in [Value([1, 2]), Value(3)] {
		a := if value is []int { value.clone() } else { value }
		println('${typeof(a).name} ${a}')
		b := if value is int { 7 } else { value }
		println('${typeof(b).name} ${b}')
	}
	for n in 0 .. 3 {
		println(pick(n, AB(B{'x'})))
	}
	println(clone_if_array(1) as int)
	println(clone_if_array([1, 2]) as []int)
}

// { dg-output-file "branch-sum-variant-1.out" }
