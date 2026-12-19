// { dg-do compile }
// Branches that leave only a loop narrow nothing after the condition.
type Command = Assign | Call

struct Assign {}

struct Call {
	text string
}

fn run(xs []Command) string {
	mut out := ''
	for x in xs {
		if x is Call {
			out += 'c'
		} else {
			continue
		}
		out += x.text // { dg-error "has no field 'text'" }
	}
	for x in xs {
		if x is Call {
			out += 'c'
		} else {
			break
		}
		out += x.text // { dg-error "has no field 'text'" }
	}
	return out
}
