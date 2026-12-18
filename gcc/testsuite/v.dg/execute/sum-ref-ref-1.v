// A match and `is` test and narrow a sum through a reference to a
// reference to it, as with the official compiler.
module main

pub type Command = Assign | Call

pub struct Assign {}

pub struct Call {
mut:
	text string
}

fn main() {
	mut arr := [&Command(Call{})]
	mut el := &arr[0]
	match mut el {
		Call {
			el.text = 'foo'
		}
		Assign {}
	}
	if mut el is Call {
		println(el.text)
	}
}

// { dg-do run }
// { dg-output "foo" }
