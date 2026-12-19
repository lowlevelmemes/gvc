// As with the official compiler, ! and ? in the initializer of a constant
// panic if the value is missing.
module main

fn parse(s string) !int {
	if s == '' {
		return error('empty')
	}
	return s.int()
}

fn maybe(s string) ?string {
	if s == '' {
		return none
	}
	return s + '!'
}

const answer = parse('42')!
const shout = maybe('hi')?

fn main() {
	println(answer)
	println(shout)
}

// { dg-output-file "const-propagate-1.out" }
