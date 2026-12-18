// As with the official compiler, an array decomposed with `...` as the last
// argument of a function that is not variadic supplies its parameters
// from its first elements.
module main

fn two(a string, b string) {
	println('${a} ${b}')
}

fn three(n int, a string, b string) {
	println('${n} ${a} ${b}')
}

fn main() {
	words := ['x', 'y', 'z']
	two(...words)
	two(...words[1..])
	three(1, ...words)
	fixed := ['p', 'q']!
	two(...fixed)
}

// { dg-do run }
// { dg-output-file "decompose-1.out" }
