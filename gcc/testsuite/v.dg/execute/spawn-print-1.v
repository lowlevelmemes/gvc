// The printing builtins can be spawned, as with the official compiler: the
// thread prints what the argument makes when it is spawned.
module main

fn main() {
	mut n := 1
	t := spawn println('n is ${n}')
	n = 2
	t.wait()
	u := spawn print([1, 2])
	u.wait()
	println('')
	w := spawn eprintln('to stderr')
	w.wait()
}

// { dg-do run }
// { dg-output-file "spawn-print-1.out" }
