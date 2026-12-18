// As with the official compiler, an if guard reads a byte of a string, and
// unwraps an option field that `!= none` narrows as it is declared, and a
// local that a condition before it in the same if chain tests.
module main

fn chain(value ?int, skip bool) int {
	if value == none {
		return -1
	} else if skip {
		return 0
	} else if v := value {
		return v * 2
	}
	return -2
}

struct Holder {
	x ?string
}

fn main() {
	s := 'hey'
	if c := s[1] {
		println(c.ascii_str())
	}
	if c := s[9] {
		println(c)
	} else {
		println('out of range')
	}
	h := Holder{
		x: 'opt'
	}
	if h.x != none {
		if v := h.x {
			println(v)
		}
	}
	println('${chain(none, false)} ${chain(21, true)} ${chain(21, false)}')
}

// { dg-do run }
// { dg-output "e(\r\n|\n|\r)out of range(\r\n|\n|\r)opt(\r\n|\n|\r)-1 0 42" }
