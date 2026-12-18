// Constants that a constant names with their module's name are
// initialized before it.
module main

const derived = main.runtime_answer + 1
const runtime_answer = make_runtime_answer()

fn make_runtime_answer() int {
	return 45
}

fn main() {
	println(derived)
}

// { dg-do run }
// { dg-output "46" }
