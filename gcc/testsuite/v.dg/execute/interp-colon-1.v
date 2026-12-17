// A `:` in parentheses or brackets inside an interpolation is that of a
// named argument or of a map, not the start of a format specifier.
module main

@[params]
struct Opts {
	base  int = 10
	width int
}

fn show(n int, o Opts) string {
	return '${n}/${o.base}/${o.width}'
}

fn main() {
	m := {
		'a': 1
	}
	x := 255
	println('${show(x, base: 16)} ${show(x, base: 2, width: 9)} ${show(x)}')
	println('${[show(1, width: 3)]} ${m['a']:3} ${x:x} ${x:5}|')
	println('${show(x, base: 8):10}|')
}

// { dg-do run }
// { dg-output-file "interp-colon-1.out" }
