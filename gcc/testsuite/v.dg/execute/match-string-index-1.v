// A match on a byte of a string, which is read, as with the official V
// compiler.
module main

fn main() {
	text := 'ws'
	at := 1
	y := match text[at] {
		`w` { 1 }
		else { 3 }
	}
	println(y)
	mut z := 0
	z = match text[0] {
		`w` { 1 }
		else { 3 }
	}
	println(z)
	mut q := 0
	q = match text[at] {
		`w` { 1 }
		else { 3 }
	}
	println(q)
}

// { dg-do run }
// { dg-output-file "match-string-index-1.out" }
