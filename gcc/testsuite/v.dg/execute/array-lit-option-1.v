// An array literal for an option is one of the option's payload type.
struct Foo {
	data ?[]int
	quad ?[4]int
}

fn fixed_opt() ?[4]int {
	return [1, 2, 3, 4]!
}

fn main() {
	foo := Foo{
		data: [1, 2, 3]
		quad: [5, 6, 7, 8]!
	}
	println(foo.data or { [0] })
	println(foo.quad or { [0, 0, 0, 0]! })
	println(fixed_opt() or { [0, 0, 0, 0]! })
}

// { dg-do run }
// { dg-output-file "array-lit-option-1.out" }
