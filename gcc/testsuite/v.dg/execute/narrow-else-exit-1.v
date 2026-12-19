// { dg-do run }
// What a condition narrows stays so after an else that leaves, unless the
// body replaces it.
type Command = Assign | Call

struct Assign {}

struct Call {
	text string
}

fn pick(x Command) string {
	if x is Call {
		println('call')
	} else {
		return 'none'
	}
	return x.text
}

fn checked(x ?int) int {
	if x != none {
		println('some')
	} else {
		return -1
	}
	return x + 1
}

@[noreturn]
fn stop() {
	exit(3)
}

fn loop(xs []Command) string {
	mut out := ''
	for x in xs {
		if x is Call {
			out += 'c'
		} else if out == '' {
			return 'first'
		} else {
			if out.len > 3 {
				stop()
			} else {
				return out
			}
		}
		out += x.text
	}
	return out
}

fn replaced(c Command) string {
	mut x := c
	if mut x is Call {
		x = Command(Assign{})
	} else {
		return 'other'
	}
	return if x is Assign { 'assign' } else { 'call' }
}

fn main() {
	c := Command(Call{'t'})
	a := Command(Assign{})
	println('${pick(c)} ${pick(a)}')
	println('${checked(4)} ${checked(none)}')
	println('${loop([c, c])} ${loop([a, c])} ${loop([c, a, c])}')
	println('${replaced(c)} ${replaced(a)}')
}

// { dg-output-file "narrow-else-exit-1.out" }
