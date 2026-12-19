// As V's documentation has it, a constant may be initialized by a function
// of its name, which has a symbol of its own.
module main

const value = value()
const plain = 5

fn value() int {
	return 42
}

fn main() {
	println(value)
	println(value())
	println(plain)
}

// { dg-output-file "const-fn-name-1.out" }
