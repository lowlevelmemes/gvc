// A struct may embed a generic struct of another module with its type
// arguments, `gbox.Box[int]`, alone on its line, as with the official
// compiler.
module main

import generic_embed_1.gbox

struct IntBox {
	gbox.Box[int]
	label string
}

struct DefaultBox {
	gbox.Box[string] = gbox.Box[string]{
		value: 'x'
	}
}

fn main() {
	b := IntBox{
		Box:   gbox.Box[int]{
			value: 4
		}
		label: 'l'
	}
	println(b.get())
	println(b.value)
	println(DefaultBox{}.value)
}
